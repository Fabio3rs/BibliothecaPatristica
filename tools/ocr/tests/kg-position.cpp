#!/usr/bin/env -S cxx_execute --package=openssl --package=tiktokencxx --package=libpcre2-8

import std;
import nlohmann_json;
import pdfocr.ocr.kg_position;

namespace {
using J = nlohmann::json;
using S = std::string;
using namespace pdfocr::ocr::kg;
void check(bool ok, const S &label) {
    if (!ok) {
        throw std::runtime_error(label);
    }
}
} // namespace

int main() try {
    J blocks = J::array();
    auto add = [&](S id, S content) {
        blocks.push_back({{"id", id}, {"section", "s1"}, {"text", content}});
    };
    add("PL001:p1:b1@0", "prior");
    add("PL001:p1:b1@5", "λ Ego credo\nunum verum Deum patrem, æternum, test.");
    for (int n = 2; n < 100; ++n) {
        add(std::format("PL001:p{}:b1@0", n),
            "unum verum Deum patrem, æternum,");
    }
    const auto report =
        position_benchmark(blocks, J::array({"Ego credo"}), {1200});
    auto ref = report.at("references").front();
    check(ref.at("start_byte") == 5 + S("λ Ego credo\n").size(),
          "Offset UTF-8");
    check(ref.at("quote") == "unum verum Deum patrem, æternum,", "Cinco itens");
    check(report.at("trials").size() == 5, "Posições");
    for (const auto &trial : report.at("trials")) {
        auto text = trial.at("messages")[1].at("content").get<S>();
        check(text.contains("prior\n\n[PL001:p1:b1@5]"), "Bloco preservado");
        check(std::abs(trial.at("actual_percent").get<double>() -
                       trial.at("target_percent").get<int>()) < 3,
              "Posição");
    }
    J answer = {{"locator", ref.at("locator")},
                {"quote", "unum  verum\nDeum patrem, æternum,"}};
    check(score_position(ref, answer).at("both") == true, "Espaçamento");
    answer["locator"] = "outro";
    check(score_position(ref, answer).at("both") == false,
          "Localizador errado");
    answer["locator"] = ref.at("locator");
    answer["quote"] = "unum verum Deum patrem, aeternum,";
    check(score_position(ref, answer).at("quote") == false, "Ligadura");
    for (const S cue : {"unum verum", "test.", "ausente", "Ego cred"}) {
        bool rejected = false;
        try {
            position_benchmark(blocks, J::array({cue}), {1200});
        } catch (const std::invalid_argument &) {
            rejected = true;
        }
        check(rejected, "Pista inválida");
    }
    std::println("kg-position OK");
} catch (const std::exception &e) {
    std::println(stderr, "kg-position test: {}", e.what());
    return 1;
}
