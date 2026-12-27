export module pdfocr.ocr.kg_scripture;
import std;
import nlohmann_json;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_single;
import pdfocr.ocr.kg_summaries;
import pdfocr.ocr.kg_unicode;

namespace pdfocr::ocr::kg::scripture {
namespace {
using J = nlohmann::json;
using S = std::string;
using Reader = summaries::Reader;

J marker(const J &block, const S &raw) {
    const auto loc = block.at("id").get<S>();
    const auto &text = block.at("text").get_ref<const S &>();
    const auto pos = text.find(raw), at = loc.rfind('@');
    if (at == S::npos || blank(raw) || pos == S::npos ||
        text.find(raw, pos + 1) != S::npos) {
        return nullptr;
    }
    const auto cuts = grapheme_boundaries(text);
    if (!cuts.at(pos) || !cuts.at(pos + raw.size())) {
        return nullptr;
    }
    const auto start = std::stoull(loc.substr(at + 1)) + pos;
    return {{"locator", loc.substr(0, at)},
            {"start_byte", start},
            {"end_byte", start + raw.size()}};
}

// Recognize the narrow abbreviated form independently of the old index.
// Require a canonical Roman numeral, parentheses and a verse number.
int chapter(S value) {
    for (auto &c : value) {
        if (c >= 'a' && c <= 'z') {
            c -= 32;
        }
    }
    int n = 0;
    for (const auto &[token, amount] :
         std::initializer_list<std::pair<S, int>>{{"L", 50},
                                                  {"XL", 40},
                                                  {"X", 10},
                                                  {"IX", 9},
                                                  {"V", 5},
                                                  {"IV", 4},
                                                  {"I", 1}}) {
        while (value.starts_with(token)) {
            n += amount;
            value.erase(0, token.size());
        }
    }
    if (n < 1 || n > 66 || !value.empty()) {
        return 0;
    }
    return n;
}
void discover(const J &block, const std::set<std::pair<S, S>> &known, J &out) {
    static const std::regex pattern(
        R"(\((Esai\.\s*((?:L?X{0,3}|XL)(?:IX|IV|V?I{0,3})),\s*([1-9][0-9]{0,2}))\))",
        std::regex::icase);
    const auto &text = block.at("text").get_ref<const S &>();
    const auto loc = block.at("id").get<S>();
    for (std::sregex_iterator it(text.begin(), text.end(), pattern), end;
         it != end; ++it) {
        const auto raw = (*it)[1].str();
        const auto ch = chapter((*it)[2].str());
        if (!ch || known.contains({loc, raw})) {
            continue;
        }
        auto span = marker(block, raw);
        if (span.is_null()) {
            continue;
        }
        out.push_back({{"locator", loc},
                       {"ocr_reference", raw},
                       {"span", span},
                       {"book", "Isaiah"},
                       {"chapter", ch},
                       {"verse", std::stoi((*it)[3].str())},
                       {"review_required", true},
                       {"argument_usage", "unassigned"}});
    }
}
J inventory(const J &spans, const J &candidates) {
    J markers = J::array(), discovered = J::array();
    std::map<S, const J *> blocks;
    std::set<std::pair<S, S>> known;
    for (const auto &b : spans) {
        blocks.emplace(b.at("id").get<S>(), &b);
    }
    for (const auto &r : candidates) {
        auto loc = r.at("locator").get<S>(), raw = r.at("raw").get<S>(),
             id = r.at("id").get<S>();
        known.emplace(loc, raw);
        J span =
            blocks.contains(loc) ? marker(*blocks.at(loc), raw) : J(nullptr);
        markers.push_back({{"reference_id", id},
                           {"locator", loc},
                           {"ocr_reference", raw},
                           {"span", span},
                           {"position_resolved", !span.is_null()}});
    }
    for (const auto &b : spans) {
        discover(b, known, discovered);
    }
    const auto readings = parse_json(
        read_kg_input("tools/knowledge_graph/scripture-readings.json"));
    for (auto *list : {&markers, &discovered}) {
        for (auto &item : *list) {
            if (item.at("span").is_null()) {
                continue;
            }
            const auto loc = item.at("locator").get<S>();
            for (const auto &r : readings) {
                if (r.at("locator") == loc &&
                    r.at("ocr_reference") == item.at("ocr_reference") &&
                    r.at("span_sha256") ==
                        sha256_hex(
                            blocks.at(loc)->at("text").get_ref<const S &>())) {
                    item["manual_reading"] = r;
                }
            }
        }
    }
    return {{"markers", markers},
            {"additional_candidates", discovered},
            {"semantic_support", "not_evaluated"}};
}
} // namespace

// Mutates only a temporary projection. Keep the original usage evidence
// separate from the editorial reference mark and never create an argument.
export nlohmann::json reconcile(const nlohmann::json &input,
                                nlohmann::json &projection) {
    auto report =
        inventory(input.at("blocks"), input.at("reference_candidates"));
    auto &markers = report.at("markers");
    J uses = J::array();
    std::map<S, std::size_t> refs;
    std::map<S, std::pair<S, S>> evidence;
    std::set<S> reserved;
    for (const auto &field : {"blocks", "concepts", "arguments",
                              "reference_candidates", "evidence"}) {
        for (const auto &row : input.at(field)) {
            reserved.insert(row.at("id").get<S>());
        }
    }
    for (const auto &field : {"entities", "issues", "extra_evidence"}) {
        for (const auto &row : projection.at(field)) {
            reserved.insert(row.at("id").get<S>());
        }
    }
    auto reserve_ids = [&](const J &ids) {
        for (const auto &id : ids) {
            reserved.insert(id.get<S>());
        }
    };
    reserve_ids(input.at("unresolved_evidence_ids"));
    for (const auto &entry : projection.at("entries")) {
        reserve_ids(entry.at("attribution_evidence_ids"));
        for (const auto &ref : entry.at("references")) {
            reserve_ids(ref.at("evidence_ids"));
        }
    }
    for (const auto *list : {&input.at("evidence"),
                             &std::as_const(projection).at("extra_evidence")}) {
        for (const auto &ev : *list) {
            evidence.emplace(
                ev.at("id").get<S>(),
                std::pair{ev.at("locator").get<S>(), ev.at("quote").get<S>()});
        }
    }
    for (std::size_t i = 0; i < markers.size(); ++i) {
        refs.emplace(markers[i].at("reference_id").get<S>(), i);
    }
    std::size_t count = 0;
    for (auto &entry : projection.at("entries")) {
        for (auto &ref : entry.at("references")) {
            const auto id = ref.at("reference_id").get<S>();
            auto &ids = ref.at("evidence_ids");
            J use = {{"argument_id", entry.at("argument_id")},
                     {"reference_id", id},
                     {"usage", ref.at("usage")},
                     {"usage_evidence_ids", ids},
                     {"semantic_support", "not_evaluated"},
                     {"status", "unresolved"}};
            if (refs.contains(id) &&
                markers[refs.at(id)].at("position_resolved") == true &&
                ids.is_array() && !ids.empty()) {
                auto &m = markers[refs.at(id)];
                const auto raw = m.at("ocr_reference").get<S>(),
                           loc = m.at("locator").get<S>();
                bool same = false, cited = false, valid = true;
                for (const auto &v : ids) {
                    auto it = evidence.find(v.get<S>());
                    if (it == evidence.end()) {
                        valid = false;
                        continue;
                    }
                    if (it->second.first == loc) {
                        same = true;
                        cited |= it->second.second.contains(raw);
                    }
                }
                use["same_span"] = same;
                if (valid && cited) {
                    use["status"] = "supplied";
                }
                if (valid && !cited) {
                    if (!m.contains("marker_evidence_id")) {
                        S fresh = "__marker_" + id;
                        while (!reserved.insert(fresh).second) {
                            fresh += "_";
                        }
                        m["marker_evidence_id"] = fresh;
                        projection.at("extra_evidence")
                            .push_back({{"id", fresh},
                                        {"locator", loc},
                                        {"quote", raw}});
                    }
                    ids.push_back(m.at("marker_evidence_id"));
                    use["status"] = "marker_recovered";
                    ++count;
                }
            }
            uses.push_back(std::move(use));
        }
    }
    report["uses"] = std::move(uses);
    report["recovered_uses"] = count;
    return report;
}
// Independent of model/provider. Only query the pages represented by a
// resolved marker. The database's offsets are not prepared OCR offsets.
export void enrich(nlohmann::json &report, const nlohmann::json &bounds,
                   const std::string &directory) {
    if (report.at("markers").empty() &&
        report.at("additional_candidates").empty()) {
        return;
    }
    auto path = std::filesystem::path(directory);
    Reader citations((path / "scripture_citations.db").string());
    Reader summaries_db((path / "summary_scripture_citations_v3.db").string());
    Reader bible((path / "canonical_bibles.db").string());
    const auto catalog =
        parse_json(read_kg_input("tools/knowledge_graph/bible-books.json"));
    const J cross = bounds.is_object()
                        ? bounds.value("cross_references", J::object())
                        : J::object();
    const auto version = cross.value("version", "VulgClementine");
    report["version"] = version;
    auto verse = [&](const S &book, int chapter, int number) {
        return bible.rows(
            "SELECT "
            "json_object('book',book,'chapter',chapter,'verse',verse,'text',"
            "text) FROM verses WHERE version=? AND book=? AND chapter=? AND "
            "verse=?",
            {version, book, std::to_string(chapter), std::to_string(number)});
    };
    for (auto key : {"markers", "additional_candidates"}) {
        for (auto &m : report.at(key)) {
            if (m.at("span").is_null()) {
                continue;
            }
            const auto loc = m.at("locator").get<S>(),
                       raw = m.at("ocr_reference").get<S>();
            const auto p = loc.find(":p"), b = loc.find(":b");
            if (p == S::npos || b == S::npos || b <= p + 2) {
                continue;
            }
            auto volume = loc.substr(0, p), page = loc.substr(p + 2, b - p - 2);
            auto block = std::to_string(std::stoi(loc.substr(b + 2)) - 1);
            auto rows = citations.rows(R"sql(
SELECT json_object('occurrence_id',o.occurrence_id,'book_key',o.book_key,
 'chapter',o.chapter_start,'verse',o.verse_start,'ref_norm',o.ref_norm,
 'status',o.normalization_status,'is_range',o.is_range,'open_ended',o.open_ended)
FROM citation_files f JOIN citation_groups g USING(file_id)
JOIN citation_occurrences o USING(group_id)
WHERE f.volume_id=? AND f.physical_file_seq=? AND g.block_index=? AND g.citation_raw=?
ORDER BY o.occurrence_id)sql",
                                       {volume, page, block, raw});
            m["occurrences"] = rows;
            m["mentions"] = summaries_db.rows(R"sql(
SELECT json_object('mention_id',s.id,'origin',s.source_origin,'canonical_key',r.canonical_key)
FROM pages p JOIN scripture_mentions s ON p.id=s.page_id
JOIN scripture_references r ON r.id=s.reference_id
WHERE p.volume_id=? AND p.physical_page=? AND s.raw_reference=? ORDER BY s.id)sql",
                                              {volume, page, raw});
            if (m.contains("manual_reading")) {
                const auto &alt = m.at("manual_reading").at("review_candidate");
                m["manual_candidate_verses"] =
                    verse(alt.at("book").get<S>(), alt.at("chapter").get<int>(),
                          alt.at("verse").get<int>());
            }
            if (m.contains("book")) {
                m["canonical_candidates"] =
                    verse(m.at("book").get<S>(), m.at("chapter").get<int>(),
                          m.at("verse").get<int>());
                continue;
            }
            if (rows.size() != 1 || rows[0].at("status") != "normalized" ||
                rows[0].at("is_range") != 0 || rows[0].at("open_ended") != 0 ||
                !rows[0].at("verse").is_number_integer() ||
                !rows[0].at("chapter").is_number_integer() ||
                !rows[0].at("book_key").is_string() ||
                !catalog.contains(rows[0].at("book_key").get<S>())) {
                m["review_required"] = true;
                continue;
            }
            auto book = catalog.at(rows[0].at("book_key").get<S>()).get<S>();
            m["canonical_candidates"] =
                verse(book, rows[0].at("chapter").get<int>(),
                      rows[0].at("verse").get<int>());
            if (cross.contains("scripture")) {
                for (const auto &r : cross.at("scripture")) {
                    if (r.at("locator") == loc && r.at("raw") == raw &&
                        r.value("book", "") == book &&
                        r.contains("alternative_for_review")) {
                        const auto &alt = r.at("alternative_for_review");
                        m["alternative_for_review"] =
                            verse(book, alt.at("chapter").get<int>(),
                                  alt.at("verse").get<int>());
                    }
                }
            }
            auto expected =
                std::format("|{}|{}:{}", rows[0].at("book_key").get<S>(),
                            rows[0].at("chapter").get<int>(),
                            rows[0].at("verse").get<int>());
            m["indices_agree"] =
                m.at("mentions").size() == 1 && m.at("mentions")[0]
                                                    .at("canonical_key")
                                                    .get<S>()
                                                    .ends_with(expected);
            m["review_required"] = m.contains("alternative_for_review") ||
                                   m.at("canonical_candidates").size() != 1 ||
                                   m.contains("manual_reading") ||
                                   !m.at("indices_agree").get<bool>();
        }
    }
}

export nlohmann::json scan(const nlohmann::json &blocks,
                           const std::string &directory,
                           const std::string &version) {
    Reader db(
        (std::filesystem::path(directory) / "scripture_citations.db").string());
    J candidates = J::array();
    for (const auto &block : blocks) {
        const auto loc = block.at("id").get<S>();
        const auto p = loc.find(":p"), b = loc.find(":b");
        auto page = loc.substr(p + 2, b - p - 2);
        auto index = std::to_string(std::stoi(loc.substr(b + 2)) - 1);
        auto rows = db.rows(R"sql(SELECT json_object('raw',g.citation_raw)
            FROM citation_files f JOIN citation_groups g USING(file_id)
            WHERE f.volume_id=? AND f.physical_file_seq=? AND g.block_index=?
            GROUP BY g.citation_raw ORDER BY min(g.source_start),g.citation_raw)sql",
                            {loc.substr(0, p), page, index});
        for (const auto &row : rows) {
            if (block.at("text").get_ref<const S &>().contains(
                    row.at("raw").get_ref<const S &>())) {
                candidates.push_back(
                    {{"id", "M" + std::to_string(candidates.size() + 1)},
                     {"locator", loc},
                     {"raw", row.at("raw")}});
            }
        }
    }
    auto report = inventory(blocks, candidates);
    enrich(report, {{"cross_references", {{"version", version}}}}, directory);
    return report;
}
} // namespace pdfocr::ocr::kg::scripture
