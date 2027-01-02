#!/usr/bin/env -S cxx_execute --package=openssl
import std;
import nlohmann_json;
import pdfocr.ocr.kg_store;
import pdfocr.ocr.kg_single;
import pdfocr.ocr.kg_contract;

using J = nlohmann::json;
using S = std::string;

int main(int argc, char **argv) try {
    using namespace pdfocr::ocr::kg;
    if (argc != 3) {
        throw std::invalid_argument("Uso: kg-consolidate.cpp banco plano.json");
    }
    const auto plan = parse_json(read_kg_input(argv[2]));
    RunStore db(argv[1], false);
    J graph = {{"work", plan.at("work")}, {"units", J::object()},
               {"links", J::array()}, {"status", "experimental"}};
    auto &units = graph.at("units");
    for (const auto &source : plan.at("sources")) {
        const auto record = db.record(source.at("run").get<std::int64_t>());
        const auto &prompt = record.at("prompt");
        const auto &result = record.at("result");
        const auto unit = prompt.at("target").get<S>();
        if (prompt.at("kind") != "kg-work-v1" || result.at("status") != "valid" ||
            prompt.at("manifest").at("work_key") != plan.at("work") ||
            record.at("request_sha256") != source.at("sha256") ||
            unit == "all" || units.contains(unit)) {
            throw std::invalid_argument("Fonte incompatível ou repetida: " + unit);
        }
        auto &out = units[unit];
        out = source;
        const auto &ex = result.at("extraction");
        out["warnings"] = ex.at("warnings");
        for (const auto key : {"arguments", "concepts", "evidence"}) {
            for (const auto &node : ex.at(key)) {
                const auto id = node.at("id").get<S>();
                if (out[key].contains(id)) {
                    throw std::invalid_argument("ID repetido: " + id);
                }
                out[key][id] = node;
            }
        }
    }
    if (units.size() < 2) {
        throw std::invalid_argument("São necessárias duas ou mais unidades");
    }
    // Cada ponta é [seção, argumento, evidência]. IDs são locais à seção.
    auto check = [&](const J &end) {
        if (!end.is_array() || end.size() != 3) {
            throw std::invalid_argument("Ponta inválida");
        }
        const auto &unit = units.at(end.at(0).get<S>());
        const auto &arg = unit.at("arguments").at(end.at(1).get<S>());
        const auto &ids = arg.at("evidence_ids");
        const auto &ev = unit.at("evidence").at(end.at(2).get<S>());
        if (std::find(ids.begin(), ids.end(), end.at(2)) == ids.end() ||
            ev.at("quote").get<S>().empty() || ev.at("locator").get<S>().empty()) {
            throw std::invalid_argument("Evidência sem suporte: " + end.dump());
        }
    };
    for (const auto &link : plan.at("links")) {
        const auto &a = link.at("from");
        const auto &b = link.at("to");
        check(a);
        check(b);
        if (a.at(0) == b.at(0) || link.at("relation").get<S>().empty() ||
            link.at("reason").get<S>().empty()) {
            throw std::invalid_argument("Relação entre unidades inválida");
        }
        graph["links"].push_back({{"from", a}, {"to", b},
                                  {"relation", link.at("relation")},
                                  {"reason", link.at("reason")}, {"status", "review"}});
    }
    std::println("{}", graph.dump());
} catch (const std::exception &e) {
    std::println(stderr, "kg-consolidate: {}", e.what());
    return 2;
}
