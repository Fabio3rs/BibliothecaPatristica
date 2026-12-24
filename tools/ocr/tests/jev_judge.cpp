#!/usr/bin/env -S cxx_execute

import std;
import cpprequests;
import sqlite3;
import leptonica;
import pdfocr.ocr.jev;
import pdfocr.ocr.jev_judge;
import pdfocr.ocr.jev_judge_store;
import pdfocr.ocr.jev_judge_report;

namespace j = pdfocr::ocr::judge;
namespace jev = pdfocr::ocr::jev;
using J = nlohmann::json;
void check(bool value,
           std::source_location loc = std::source_location::current()) {
    if (!value) {
        throw std::runtime_error(
            std::format("regressão jev judge {}", loc.line()));
    }
}
void reject(auto fn) {
    try {
        fn();
    } catch (const std::runtime_error &) {
        return;
    }
    check(false);
}
std::string fixture(bool two) {
    std::unique_ptr<PIX, void (*)(PIX *)> p(pixCreate(500, 60, 1),
                                            [](PIX *x) { pixDestroy(&x); });
    for (int i = 0; i < 500; ++i) {
        for (int y = 10; y < 25; ++y) {
            if (i % 10 < 6) {
                pixSetPixel(p.get(), i, y, 1);
                if (two) {
                    pixSetPixel(p.get(), i, y + 28, 1);
                }
            }
        }
    }
    unsigned char *bytes = nullptr;
    std::size_t n = 0;
    check(!pixWriteMemPng(&bytes, &n, p.get(), 0));
    std::unique_ptr<unsigned char, void (*)(void *)> data(bytes, lept_free);
    return {reinterpret_cast<const char *>(bytes), n};
}
int main() {
    auto one = fixture(false);
    check(jev::single_row(one) && !jev::single_row(fixture(true)));
    check(j::multiline("a\nb") && j::multiline("a\\nb") &&
          j::multiline("a\u2028b"));
    check(j::watermark("DIGITIZED by Google") && j::watermark("Google Books"));
    check(j::clean(" α\u0301   test ") == "ά test" &&
          j::split("α\u0301").size() == 1);
    auto image = jev::prepare_image(one);
    std::string ref = "Historia ἁγία, λόγος et littera.";
    auto cases =
        j::experiments("benchmark", J::object(), ref, "negative", 42, 2);
    check(cases ==
          j::experiments("benchmark", J::object(), ref, "negative", 42, 2));
    std::map<std::string, int> counts;
    for (auto &t : cases) {
        auto request = j::payload(image, t, "judge");
        auto kind = t.at("kind").get<std::string>();
        ++counts[kind];
        check(!request.dump().contains("expected") &&
              !request.dump().contains("version_id"));
        if (kind == "substitution") {
            auto a = j::split(ref),
                 b = j::split(t.at("input").get<std::string>());
            check(a.size() == b.size());
            int diff = 0;
            for (std::size_t i = 0; i < a.size(); ++i) {
                diff += a[i] != b[i];
            }
            check(diff == 1);
        }
        J raw;
        if (t.at("input").is_string()) {
            check(request.at("questions").size() == 6);
            for (auto item : request.at("questions").items()) {
                raw["answers"][item.key()] = {{"type", "noul"}, {"noul", .95}};
            }
            check(j::parse(raw.dump(), t).at("exact_match") == .95);
            raw["answers"]["exact_match"]["noul"] = 1.01;
        } else {
            raw["answers"]["best"] = {
                {"type", "choice"},
                {"choice", "none"},
                {"confidence", .9},
                {"probabilities",
                 {{"none", .9}, {"C001", .05}, {"C002", .05}}}};
            check(j::parse(raw.dump(), t).at("choice") == "none");
            raw["answers"]["best"]["choice"] = "missing";
        }
        reject([&] { j::parse(raw.dump(), t); });
    }
    check(counts["substitution"] == 3 && counts["paired"] == 6 &&
          counts["none_control"] == 2 && counts["diacritic"] == 1);
    j::Database db(":memory:", true);
    db.row(
        db.query("create table lines(id integer primary key, "
                 "status,reviewed_text,tesseract_text,qwen_text,line_image)"));
    db.row(
        db.query("create table line_versions(id integer primary key,line_id "
                 "INTEGER,model,provider,text_content,is_current,updated_at)"));
    db.row(db.query("insert into lines values(1,'corrected',?,NULL,NULL,?)",
                    {ref, one}));
    db.row(db.query("insert into line_versions "
                    "values(1,1,'m','p','old'||char(10)||'text',0,1)"));
    j::Sample sample{.id = 1};
    check(db.load(sample, "benchmark", "reviewed", 1) == "newline");
    db.row(db.query("delete from line_versions"));
    check(db.load(sample, "benchmark", "reviewed", 1).empty());
    db.row(db.query("INSERT INTO line_versions VALUES(1,1,'m','p','A "
                    "b',1,1),(2,1,'m','p','old',1,0),(3,1,'m2','p','Ab',1,1),("
                    "4,1,'m3','p','X',1,1)"));
    j::Sample votes{.id = 1};
    check(db.load(votes, "choice", "reviewed", 1).empty());
    check(votes.candidates.size() == 2 &&
          votes.candidates.at("Ab").size() == 2);
    db.row(db.query("INSERT INTO lines VALUES(2,'inferred',NULL,NULL,NULL,?)",
                    {one}));
    J record = {{"line_id", 2},         {"text_source", "weighted_consensus"},
                {"consensus_score", 3}, {"models", {"migne", "vlm"}},
                {"text", ref},          {"source_png_sha256", sample.source}};
    std::istringstream input(record.dump());
    j::TrainingManifest manifest;
    manifest.read(input, "");
    check(manifest.ids.size() == 1);
    j::Sample weighted{.id = 2};
    check(db.load(weighted, "benchmark", "weighted_consensus", 1,
                  &manifest.items.at(2))
              .empty());
    check(weighted.reference == ref);
    record["source_png_sha256"] = "stale";
    check(db.load(weighted, "score", "weighted_consensus", 1, &record) ==
          "image_changed");
    db.start("r", J::object());
    for (auto &t : cases) {
        if (t.at("input").is_string()) {
            t["hash"] = t.at("input");
            db.save("r", sample, t,
                    {{"exact_match", t.at("kind") == "original" ? .9 : .1}},
                    {});
        }
    }
    check(db.cached(sample, ref).has_value());
    auto report = j::report(db, "r");
    check(report.at("scores").at("substitution").at("wins") == 3);
    std::println("JEV judge offline: ok");
}
