#!/usr/bin/env -S cxx_execute --package=openssl --package=tiktokencxx --package=libpcre2-8

import std;
import nlohmann_json;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_position_run;

namespace {
using namespace pdfocr::ocr::kg;
using J = nlohmann::json;
using S = std::string;
namespace fs = std::filesystem;
void check(bool ok, const S &label) {
    if (!ok) {
        throw std::runtime_error(label);
    }
}
void reject(auto fn) {
    try {
        fn();
    } catch (const std::invalid_argument &) {
        return;
    }
    throw std::runtime_error("Aceitou entrada inválida");
}
struct Fixture {
    fs::path path = fs::temp_directory_path() /
                    std::format("kg-position-run-{}", std::random_device{}());
    Fixture() { check(fs::create_directory(path), "Diretório"); }
    ~Fixture() {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
};
J plan() {
    J p = {{"schema_version", "kg-position-v1"},
           {"work_key", "test"},
           {"references", J::array()},
           {"trials", J::array()}};
    for (unsigned probe : {1u, 2u, 3u}) {
        const auto cue = "cue" + std::to_string(probe);
        p["references"].push_back(
            {{"probe", probe},
             {"locator", "p1:b1@0"},
             {"quote", "unum verum Deum patrem, æternum,"},
             {"cue", cue}});
        for (unsigned window : {8000u, 32000u}) {
            for (unsigned position : {10u, 50u, 90u}) {
                J messages = J::array(
                    {J{{"role", "system"}, {"content", "Return JSON."}},
                     J{{"role", "user"},
                       {"content", std::format("{} {} [p1:b1@0]\n{} unum verum "
                                               "Deum patrem, æternum,\nCue: {}",
                                               window, position, cue, cue)}}});
                p["trials"].push_back(
                    {{"id", pdfocr::ocr::sha256_hex(messages.dump())},
                     {"input_tokens", window},
                     {"messages", messages},
                     {"window", window},
                     {"probe", probe},
                     {"actual_percent", position},
                     {"target_percent", position}});
            }
        }
    }
    return p;
}
int sent = 0;
J envelope(bool center) {
    J a = {{"quote", "unum verum Deum patrem, æternum,"},
           {"locator", center ? "wrong" : "p1:b1@0"}};
    J r = {{"usage", {{"prompt_tokens", 10}, {"completion_tokens", 7}}},
           {"model", "mock"},
           {"service_tier", "default"}};
    r["choices"][0] = {{"finish_reason", "stop"},
                       {"message", {{"content", a.dump()}}}};
    return r;
}
J fake(const ProviderConfig &, const J &req, const ChatDecoder &decode) {
    ++sent;
    const auto &body = req.at("body");
    check(body.at("service_tier") == "default" &&
              body.at("model") == "gpt-6.2-sol" &&
              body.at("reasoning_effort") == "low" &&
              body.at("max_completion_tokens") == 2048,
          "SDK");
    auto text = body.at("messages").at(1).at("content").get<S>();
    return decode(req, envelope(text.contains(" 50 ")).dump());
}
} // namespace
int main() try {
    Fixture f;
    auto p = plan();
    PositionRun o;
    o.provider.tier = "default";
    auto run = [&] { return run_position(p, o, fake); };
    check(run().at("planned_calls") == 12 && sent == 0, "Prévia");
    o.execute = true;
    reject(run);
    o.database = (f.path / "runs.db").string();
    o.limit = 1;
    check(run().at("submitted") == 1 && sent == 1, "Limite");
    o.limit = 0;
    auto report = run();
    check(sent == 12 && report.at("cached") == 1 &&
              report.at("totals").at("both") == 8 &&
              report.at("center_gap")[0].at("edges_minus_center_pp") == 100,
          "Retomada e efeito central");
    o.execute = false;
    o.suite = "full";
    auto offline = run();
    check(offline.at("planned_calls") == 6 &&
              offline.at("usage").at("completion_tokens") == 84 &&
              offline.at("trials")[6].at("service_tier") == "default",
          "Consulta sem rede");
    o = PositionRun{};
    o.provider.tier = "flex";
    reject(run);
    o.provider.model = "gpt-6.1-sol";
    check(run().at("planned_calls") == 12, "Flex em modelo compatível");
    o = PositionRun{};
    o.export_batch = true;
    auto batch = run();
    check(batch.size() == 12 && !batch[0].at("body").contains("service_tier"),
          "Batch");
    o.export_batch = false;
    o.batch_results = (f.path / "out.jsonl").string();
    J ok = {{"custom_id", batch[0].at("custom_id")},
            {"response", {{"status_code", 200}, {"body", envelope(false)}}}};
    J truncated = ok;
    truncated["custom_id"] = batch[1].at("custom_id");
    truncated["response"]["body"]["choices"][0]["finish_reason"] = "length";
    J error = {{"custom_id", batch[2].at("custom_id")},
               {"error", {{"code", "batch_expired"}}}};
    std::ofstream(o.batch_results) << error.dump() << "\n"
                                   << truncated.dump() << "\n"
                                   << ok.dump() << "\n";
    auto summary = run();
    check(summary.at("totals").at("completed") == 3 &&
              summary.at("totals").at("both") == 1 &&
              summary.at("totals").at("truncated") == 1 &&
              summary.at("center_gap")[0].at("paired_probes") == 0,
          "Retorno parcial e desordenado");
    std::ofstream(o.batch_results, std::ios::app) << ok.dump() << "\n";
    reject(run);
    o = PositionRun{};
    p["trials"][6]["messages"][1]["content"] = "outra mensagem";
    reject(run);
    check(sent == 12, "Envio inesperado");
    std::println("kg-position-run OK");
} catch (const std::exception &e) {
    std::println(stderr, "kg-position-run test: {}", e.what());
    return 1;
}
