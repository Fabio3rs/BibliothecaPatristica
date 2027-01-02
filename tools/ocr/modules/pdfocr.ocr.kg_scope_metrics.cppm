export module pdfocr.ocr.kg_scope_metrics;
import std;
import nlohmann_json;
namespace pdfocr::ocr::kg {
namespace scope_metrics {
using J = nlohmann::json;
using S = std::string;
using N = std::size_t;
J ratio(N a, N b) {
    if (!b) {
        return nullptr;
    }
    return double(a) / b;
}
struct Region {
    N offset, base, length;
    S block;
};
} // namespace scope_metrics
export nlohmann::json scope_profile(const nlohmann::json &blocks,
                                    const nlohmann::json &result) {
    using namespace scope_metrics;
    std::map<S, Region> regions;
    S text;
    for (const auto &block : blocks) {
        auto id = block.at("id").get<S>();
        auto at = id.rfind('@');
        auto &part = block.at("text").get_ref<const S &>();
        regions.emplace(id, Region{text.size(), std::stoull(id.substr(at + 1)),
                                   part.size(), id.substr(0, at)});
        text += part;
    }
    std::vector<bool> used(text.size());
    std::set<S> cited, ids;
    N context = 0;
    for (const auto &m : result.at("validation").at("evidence_matches")) {
        if (!m.at("accepted").get<bool>() || m.at("method") != "exact") {
            continue;
        }
        auto it = regions.find(m.at("locator").get<S>());
        if (it == regions.end()) {
            ++context;
            continue;
        }
        const auto &reg = it->second;
        auto &p = m.at("prepared_block");
        auto start = p.at("start_byte").get<N>(),
             end = p.at("end_byte").get<N>();
        if (p.at("locator") != reg.block || start < reg.base || start >= end ||
            end > reg.base + reg.length) {
            throw std::invalid_argument("Intervalo de evidência inválido");
        }
        ids.insert(m.at("evidence_id").get<S>());
        cited.insert(reg.block);
        for (N i = start; i < end; ++i) {
            used[reg.offset + (i - reg.base)] = true;
        }
    }
    J ranges = J::array(), speakers = J::object(), stances = J::object();
    N bytes = 0, chars = 0, gap = 0, longest = 0, args = 0;
    for (N i = 0; i < text.size(); ++i) {
        if (!used[i]) {
            longest = std::max(longest, ++gap);
            continue;
        }
        gap = 0;
        ++bytes;
        chars += (static_cast<unsigned char>(text[i]) & 0xc0) != 0x80;
        if (!i || !used[i - 1]) {
            ranges.push_back(J::array({i, i + 1}));
        } else {
            ranges.back()[1] = i + 1;
        }
    }
    for (const auto &a : result.at("extraction").at("arguments")) {
        if (std::ranges::none_of(a.at("evidence_ids"), [&](const J &id) {
                return ids.contains(id.get<S>());
            })) {
            continue;
        }
        ++args;
        auto speaker = a.at("speaker").get<S>(),
             stance = a.at("stance").get<S>();
        speakers[speaker] = speakers.value(speaker, 0) + 1;
        stances[stance] = stances.value(stance, 0) + 1;
    }
    return J{{"arguments", args},
             {"evidence", ids.size()},
             {"outside_evidence", context},
             {"blocks", cited},
             {"block_count", cited.size()},
             {"speakers", speakers},
             {"stances", stances},
             {"covered_bytes", bytes},
             {"covered_codepoints", chars},
             {"total_bytes", text.size()},
             {"coverage", ratio(bytes, text.size())},
             {"longest_gap_bytes", longest},
             {"ranges", ranges}};
}
namespace scope_metrics {
void validate(const J &profile, N size) {
    N prev = 0, total = 0;
    for (const auto &r : profile.at("ranges")) {
        N a = r.at(0).get<N>(), b = r.at(1).get<N>();
        if (a >= b || a < prev || b > size) {
            throw std::invalid_argument("Intervalos inconsistentes");
        }
        total += b - a;
        prev = b;
    }
    if (profile.at("total_bytes") != size ||
        profile.at("covered_bytes") != total) {
        throw std::invalid_argument("Cobertura inconsistente");
    }
}
J compare(const J &left, const J &right) {
    N size = left.at("total_bytes").get<N>();
    validate(left, size);
    validate(right, size);
    const auto &a = left.at("ranges");
    const auto &b = right.at("ranges");
    N i = 0, j = 0, common = 0;
    while (i < a.size() && j < b.size()) {
        N lo = std::max(a[i][0].get<N>(), b[j][0].get<N>()),
          x = a[i][1].get<N>(), y = b[j][1].get<N>();
        if (lo < std::min(x, y)) {
            common += std::min(x, y) - lo;
        }
        if (x <= y) {
            ++i;
        } else {
            ++j;
        }
    }
    N l = left.at("covered_bytes").get<N>(),
      r = right.at("covered_bytes").get<N>();
    auto blocks = left.at("blocks").get<std::set<S>>(),
         other = right.at("blocks").get<std::set<S>>();
    std::vector<S> lost, added;
    std::ranges::set_difference(blocks, other, std::back_inserter(lost));
    std::ranges::set_difference(other, blocks, std::back_inserter(added));
    return J{{"arguments_isolated", left.at("arguments")},
             {"arguments_other", right.at("arguments")},
             {"argument_count_ratio", ratio(right.at("arguments").get<N>(),
                                            left.at("arguments").get<N>())},
             {"intersection_bytes", common},
             {"isolated_bytes", l},
             {"other_bytes", r},
             {"unknown_isolated", left.at("speakers").value("unknown", 0)},
             {"unknown_other", right.at("speakers").value("unknown", 0)},
             {"uncertain_isolated", left.at("stances").value("uncertain", 0)},
             {"uncertain_other", right.at("stances").value("uncertain", 0)},
             {"retention", ratio(common, l)},
             {"jaccard", ratio(common, l + r - common)},
             {"new_bytes", r - common},
             {"only_isolated", lost},
             {"only_other", added}};
}
} // namespace scope_metrics
export nlohmann::json compare_scope(const nlohmann::json &report) {
    using namespace scope_metrics;
    if (report.at("schema_version") != "kg-scope-v1") {
        throw std::invalid_argument("Esperado kg-scope-v1");
    }
    const auto &cases = report.at("cases");
    J pairs = J::array(), pending = J::array();
    for (int n = 1; n <= 4; ++n) {
        auto key = std::to_string(n);
        auto base = "A" + key;
        for (const auto &id : {"B" + key, S("C1"), "D" + key}) {
            if (!cases.contains(id) && id.starts_with("D")) {
                continue;
            }
            auto &a = cases.at(base);
            auto &b = cases.at(id);
            if (a.at("status") != "valid" || b.at("status") != "valid") {
                pending.push_back(J::array({base, id}));
                continue;
            }
            auto row =
                compare(a.at("profiles").at(key), b.at("profiles").at(key));
            row["isolated"] = base;
            row["other"] = id;
            row["meets_experimental_thresholds"] =
                row.at("argument_count_ratio").is_number() &&
                row.at("argument_count_ratio") >= 0.90 &&
                row.at("retention").is_number() && row.at("retention") >= 0.80;
            row["coverage_warning"] = a.at("coverage_limit") == true ||
                                      b.at("coverage_limit") == true;
            pairs.push_back(row);
        }
    }
    return J{{"work_key", report.at("work_key")},
             {"model", report.at("model")},
             {"pairs", pairs},
             {"unavailable", pending}};
}
} // namespace pdfocr::ocr::kg
