export module pdfocr.ocr.volume_retry;

import std;
import openai;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.page;
import pdfocr.ocr.osd;
import pdfocr.ocr.editorial;
import pdfocr.ocr.editorial_pass;
import pdfocr.ocr.xml;
import pdfocr.ocr.regions;
import pdfocr.ocr.retry_engine;
import pdfocr.ocr.retry_policy;
import pdfocr.ocr.tesseract;
import pdfocr.ocr.volume;

namespace pdfocr::ocr::volume {
namespace fs = std::filesystem;
using Json = openai::Json;

namespace {
Box pixels(const Json &a) {
    const auto [x, y, w, h] = a.get<std::array<int, 4>>();
    return {x, y, w, h};
}

// Editorial splitting preserves the sequence of targets. Check each identity,
// including the physical words when one TSV line spans multiple columns.
ReconstructedPage restore(const PreparedPage &input, const Json &base) {
    ReconstructedPage page{input.plan.geometry};
    page.image = input.image;
    page.png_sha256 = input.png_sha256;
    page.classification_key = input.classification_key;
    page.engine_version = tesseract_version();
    for (const auto &block : base.at("blocks")) {
        for (const auto &line : block.at("lines")) {
            const auto &target = input.plan.targets.at(page.readings.size());
            auto &part = page.geometry.blocks.at(target.block);
            auto &out = part.lines.at(target.line);
            if (target.original_id != line.at("source_id") || part.source_block != block.at("source_block_row") ||
                out.source_line != line.at("source_row") || Json(out.source_words) != line.at("source_words")) {
                throw std::runtime_error("Geometria incompatível com o cache regional");
            }
            out.text = line.at("text").get<std::string>();
            LineReading r{target};
            r.profile = line.at("profile").get<std::string>();
            r.psm = line.at("psm").get<int>();
            r.status = line.at("status").get<std::string>();
            r.error = line.at("error").get<std::string>();
            if (!line.at("ocr_bbox").is_null()) {
                r.ocr_box = pixels(line.at("ocr_bbox"));
            }
            for (const auto &w : line.at("words")) {
                r.words.push_back({w.at("text").get<std::string>(), pixels(w.at("bbox")),
                                   w.at("confidence").get<double>()});
            }
            page.readings.push_back(std::move(r));
        }
    }
    if (page.readings.size() != input.plan.targets.size() || Json(page_text(page)) != base.at("text")) {
        throw std::runtime_error("Leitura incompleta do cache regional");
    }
    return page;
}

constexpr int threshold = 50, min_confidence = 70;
constexpr double min_support = 0.5;

enum class Choice { keep, accept, script };

Choice choose(const Json &row) {
    if (row.at("decision") != "suggest" || row.contains("error")) {
        return Choice::keep;
    }
    if (row.at("source") == "osd_rescan") {
        return row.at("gain") >= 10 && row.at("candidate").at("confidence") >= min_confidence
                   ? Choice::accept : Choice::keep;
    }
    if (row.at("source") != "icu") {
        return Choice::keep;
    }
    const auto &candidate = row.at("candidate");
    if (candidate.at("confidence") >= min_confidence && candidate.at("support") >= min_support) {
        return Choice::accept;
    }
    if (candidate.at("profile") == "syr" && row.at("expected_script") == "Syriac" &&
        retry::policies(row).contains('B')) {
        return Choice::script;
    }
    return Choice::keep;
}
}

// Replay the candidate TSV through the normal word-to-line assignment. A
// partial group or an ambiguous assignment must never replace a good line.
export bool apply_candidate(ReconstructedPage &page, const Json &row, std::span<const std::size_t> positions,
           const std::string &tsv) {
    if (positions.empty() || choose(row) == Choice::keep) {
        return false;
    }
    const auto &candidate = row.at("candidate");
    const auto model = candidate.at("profile").get<std::string>();
    const auto first = positions.front();
    const auto block = page.readings.at(first).target.block;
    PagePlan plan{page.geometry};
    if ((positions.size() == 1) != (row.at("psm") == 7)) {
        return false;
    }
    for (auto i : positions) {
        const auto &target = page.readings.at(i).target;
        if (target.block != block || i != first + plan.targets.size()) {
            return false;
        }
        plan.targets.push_back(target);
        plan.geometry.blocks[block].lines[target.line].text.clear();
    }
    plan.regions.push_back({1, static_cast<int>(positions.size()), static_cast<int>(block + 1),
                            pixels(row.at("bbox_xywh")), model});
    auto proposed = reconstruct_page(std::move(plan), [&](Box, const std::string &, bool single,
                                                          std::string *out) -> std::string {
        if (single != (positions.size() == 1)) {
            return {};
        }
        *out = tsv;
        return candidate.at("text").get<std::string>();
    });
    std::size_t words = 0;
    for (const auto &r : proposed.readings) {
        if (r.status != "ok" || r.words.empty()) {
            return false;
        }
        words += r.words.size();
    }
    if (words != candidate.at("words")) {
        return false;
    }
    for (auto i : positions) {
        auto &r = page.readings[i];
        r = std::move(proposed.readings[i - first]);
        page.geometry.blocks[block].lines[r.target.line].text = proposed.line(r.target).text;
    }
    return true;
}

export Json reclassify(const PreparedPage &input, const fs::path &reference, Models &models,
                       const fs::path &output, const fs::path &versions, Json result) {
    if (output.empty()) {
        result["reclassify"] = true;
        return result;
    }
    const auto base_path = result.at("json").get<std::string>();
    std::ifstream in(base_path, std::ios::binary);
    const auto base = Json::parse(in);
    if (base.at("png_sha256") != Json(input.png_sha256)) {
        throw std::runtime_error("PNG divergente no cache regional");
    }
    retry::Reference ref;
    if (fs::exists(versions)) {
        ref = retry::lookup(versions, input.image, base);
    }
    Json fingerprint = base.at("inputs");
    Json weights = Json::object();
    for (const auto name : {"osd", "migne", "Cyrillic", "ara", "hye-calfa-n", "heb",
                            "syr", "kat", "Ethiopic", "cop"}) {
        weights[name] = models.digest(name);
    }
    fingerprint["reclassify"] = {{"version", 3}, {"script_policy", "syr-B-v1"}, {"threshold", threshold}, {"min_confidence", min_confidence},
                                 {"min_support", min_support}, {"models", weights}, {"reference", ref.source},
                                 {"base_sha256", sha256_hex(base.dump())}};
    const auto dest = output / "reclassified" / sha256_hex(fingerprint.dump());
    result["base_json"] = base_path;
    result.erase("xml");
    if (cached_result(dest, fingerprint, result)) {
        return result;
    }

    auto page = restore(input, base);
    int accepted = 0, accepted_script = 0, review = 0;
    auto groups = Json::array();
    const auto counts = retry::evaluate(base, input.image, input.bytes, ref, threshold,
        [&](Json &row, auto positions, const std::string &tsv) {
            if (row.at("decision") == "suggest") {
                const auto choice = choose(row);
                if (choice == Choice::keep) {
                    row["reason"] = "needs_stronger_evidence";
                } else if (!apply_candidate(page, row, positions, tsv)) {
                    row["reason"] = "line_assignment";
                } else {
                    row["decision"] = choice == Choice::script ? "accept_script" : "accept";
                    accepted_script += choice == Choice::script;
                    ++accepted;
                }
            }
            if (row.at("decision") == "suggest" || row.contains("error")) {
                row["decision"] = "review";
                ++review;
            }
            groups.push_back(std::move(row));
        });
    refresh_scripts(page);
    std::map<std::string, int> line_profiles;
    for (const auto &r : page.readings) {
        ++line_profiles[r.profile.empty() ? "und" : r.profile];
    }
    Json audit{{"line_profiles", line_profiles}, {"accepted", accepted},
               {"accepted_script", accepted_script}, {"review", review}, {"kept", groups.size() - accepted - review},
               {"tested", counts.trials}, {"errors", counts.errors}, {"groups", std::move(groups)}};
    std::string xml;
    if (!reference.empty()) {
        std::ifstream file(reference, std::ios::binary);
        xml.assign(std::istreambuf_iterator<char>(file), {});
        if (!file || Json(sha256_hex(xml)) != fingerprint.at("reference")) {
            throw std::runtime_error("Referência alterada durante a reclassificação");
        }
    }
    return publish_page(dest, std::move(result), fingerprint, page, xml, audit);
}

export Json confidence(const ReconstructedPage &page) {
    double sum = 0;
    int words = 0;
    for (const auto &line : page.readings) {
        for (const auto &word : line.words) {
            if (word.confidence >= 0) {
                sum += word.confidence;
                ++words;
            }
        }
    }
    return {{"words", words}, {"mean", words ? Json(sum / words) : Json(nullptr)}};
}

export Json rescan(const PreparedPage &input, const fs::path &reference, osd::Engine &engine,
                   const fs::path &output, Json result) {
    if (output.empty() || !result.contains("xml")) {
        result["osd_rescan"] = {{"status", output.empty() ? "preflight" : "no_text"}};
        return result;
    }
    const auto previous = result.at("json").get<std::string>();
    std::ifstream in(previous, std::ios::binary);
    const auto base = Json::parse(in);
    if (base.at("png_sha256") != Json(input.png_sha256)) {
        throw std::runtime_error("PNG divergente na revisão OSD");
    }
    Json fingerprint = base.at("inputs");
    fingerprint["osd_rescan"] = {{"version", 2}, {"osd_sha256", engine.sha256()},
                                  {"min_characters", 10}, {"base_sha256", sha256_hex(base.dump())}};
    const auto dest = output / "osd-rescan" / sha256_hex(fingerprint.dump());
    result["pre_osd_json"] = previous;
    result.erase("xml");
    if (cached_result(dest, fingerprint, result)) {
        return result;
    }
    auto page = restore(input, base);
    const auto before = confidence(page);
    auto groups = Json::array();
    int accepted = 0, drops = 0, scanned = 0, unchanged = 0;
    const auto counts = retry::evaluate(base, input.image, input.bytes, {}, 101,
        [&](Json &row, auto positions, const std::string &tsv) {
            ++scanned;
            if (row.value("reason", "") == "already_in_profile") {
                ++unchanged;
            }
            if (!row.contains("tested_profile") && !row.contains("error")) {
                row["original"].erase("text");
                groups.push_back(std::move(row));
                return;
            }
            if (row.contains("gain") && row.at("gain") < 0) {
                ++drops;
                row["reason"] = "confidence_drop";
            }
            if (choose(row) == Choice::accept && apply_candidate(page, row, positions, tsv)) {
                ++accepted;
                row["decision"] = "accept";
            } else {
                if (row.at("decision") == "suggest") {
                    row["reason"] = choose(row) == Choice::accept ? "line_assignment" : "low_confidence";
                }
                row["decision"] = "review";
            }
            groups.push_back(std::move(row));
        }, &engine);
    const auto proposed = confidence(page);
    const bool rollback = accepted && proposed.at("mean") < before.at("mean");
    if (rollback) {
        page = restore(input, base);
        accepted = 0;
        for (auto &row : groups) {
            if (row.at("decision") == "accept") {
                row["decision"] = "review";
                row["reason"] = "page_confidence_drop";
            }
        }
    }
    refresh_scripts(page);
    Json audit{{"scanned", scanned}, {"skipped", counts.groups - scanned}, {"unchanged", unchanged}, {"tested", counts.trials},
               {"accepted", accepted}, {"confidence_drops", drops}, {"errors", counts.errors},
               {"before", before}, {"proposed", proposed}, {"after", confidence(page)}, {"final", confidence(page)},
               {"rollback", rollback}, {"groups", std::move(groups)}};
    std::string xml;
    if (!reference.empty()) {
        xml = osd::read_bytes(reference);
        if (Json(sha256_hex(xml)) != fingerprint.at("reference")) {
            throw std::runtime_error("Referência alterada durante a revisão OSD");
        }
    }
    auto retry = base.at("reclassification");
    std::map<std::string, int> profiles;
    for (const auto &line : page.readings) {
        ++profiles[line.profile.empty() ? "und" : line.profile];
    }
    retry["line_profiles"] = profiles;
    return publish_page(dest, std::move(result), fingerprint, page, xml, retry, nullptr, audit);
}

// The original and reclassified drafts remain immutable. The third pass
// inherits the exact word/line assignments that produced the second draft.
export Json editorial_split(const PreparedPage &input, const fs::path &reference, Models &models,
                            const fs::path &output, Json result) {
    auto skip = [&](const std::string &status) {
        result["editorial_split"] = {{"status", status}};
        return result;
    };
    if (result.at("editorial") != "available") {
        return skip("missing_reference");
    }
    if (!output.empty() && !result.contains("xml")) {
        return skip("no_text");
    }
    Json weights = Json::object();
    for (const auto name : {"fra", "migne", "syr"}) {
        weights[name] = models.digest(name);
        if (weights.at(name) == "") {
            return skip("missing_model");
        }
    }
    if (output.empty()) {
        return skip("preflight");
    }
    const auto previous = result.at("json").get<std::string>();
    std::ifstream file(previous, std::ios::binary);
    const auto base = Json::parse(file);
    if (base.at("png_sha256") != Json(input.png_sha256)) {
        throw std::runtime_error("Raster divergente na divisão editorial");
    }
    Json fingerprint = base.at("inputs");
    fingerprint["editorial_split"] = {{"version", 2}, {"models", weights},
                                      {"reclassified_sha256", sha256_hex(base.dump())}};
    const auto dest = output / "editorial-split" / sha256_hex(fingerprint.dump());
    auto variant = result;
    variant["reclassified_json"] = previous;
    variant.erase("xml");
    if (cached_result(dest, fingerprint, variant)) {
        return variant;
    }
    std::ifstream in(reference, std::ios::binary);
    std::string xml(std::istreambuf_iterator<char>(in), {});
    if (!in || Json(sha256_hex(xml)) != fingerprint.at("reference")) {
        throw std::runtime_error("Referência alterada durante a divisão editorial");
    }
    auto page = restore(input, base);
    apply_editorial_lines(page, xml, true, true);
    if (Json(sha256_hex(write_page_xml(page.geometry))) != base.at("draft_sha256")) {
        throw std::runtime_error("XML reclassificado divergente");
    }
    const auto audit = split::apply(page, base, xml, [&]() -> std::string_view { return input.bytes; });
    if (audit.at("status") == "no_match") {
        return skip("no_match");
    }
    auto retry = base.at("reclassification");
    std::map<std::string, int> profiles;
    for (const auto &line : page.readings) {
        ++profiles[line.profile.empty() ? "und" : line.profile];
    }
    retry["line_profiles"] = profiles;
    auto rescan_audit = base.value("osd_rescan", Json(nullptr));
    if (!rescan_audit.is_null()) {
        rescan_audit["final"] = confidence(page);
    }
    return publish_page(dest, std::move(variant), fingerprint, page, xml, retry, audit, rescan_audit);
}
}
