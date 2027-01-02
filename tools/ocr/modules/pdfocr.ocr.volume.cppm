export module pdfocr.ocr.volume;

import std;
import tesseract;
import openai;
import pdfocr.ocr.page;
import pdfocr.ocr.editorial;
import pdfocr.ocr.xml;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.tesseract;

namespace pdfocr::ocr::volume {
namespace fs = std::filesystem;
using Json = openai::Json;

export using Files = std::map<int, std::vector<fs::path>>;

export Files discover(const fs::path &directory, std::string_view suffix) {
    Files files;
    for (const auto &entry : fs::directory_iterator(directory)) {
        const auto &path = entry.path();
        if (path.extension() != suffix || !entry.is_regular_file()) {
            continue;
        }
        const auto stem = path.stem().string();
        const auto start = stem.find_last_not_of("0123456789") + 1;
        if (start == stem.size()) {
            if (suffix == ".png") {
                throw std::invalid_argument("PNG sem número de página: " + path.string());
            }
            continue;
        }
        files[std::stoi(stem.substr(start))].push_back(path);
    }
    return files;
}

export fs::path select_file(const std::vector<fs::path> &files, const std::string &volume, int page) {
    if (files.size() == 1) {
        return files.front();
    }
    for (const auto &path : files) {
        if (path.stem() == std::format("{}-{:03}", volume, page)) {
            return path;
        }
    }
    return {};
}

namespace {
std::string read(const fs::path &path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        throw std::runtime_error("Falha na leitura de " + path.string());
    }
    return {std::istreambuf_iterator<char>(input), {}};
}

void write(const fs::path &path, const std::string &bytes) {
    std::ofstream output;
    output.exceptions(std::ios::badbit | std::ios::failbit);
    output.open(path, std::ios::binary | std::ios::noreplace);
    output << bytes;
    output.close();
}
}

// Hash each local traineddata once per volume. A model installed later changes
// the key only for pages whose regional profiles actually request that model.
export class Models {
    fs::path directory;
    std::map<std::string, std::string> hashes;

  public:
    Models() {
        tesseract::TessBaseAPI engine;
        if (engine.Init(nullptr, "eng") != 0 || !engine.GetDatapath()) {
            throw std::runtime_error("Tessdata indisponível");
        }
        directory = engine.GetDatapath();
    }

    const std::string &digest(const std::string &name) {
        if (!hashes.contains(name)) {
            const auto path = directory / (name + ".traineddata");
            hashes[name] = fs::is_regular_file(path) ? sha256_hex(read(path)) : "";
        }
        return hashes.at(name);
    }

    Json describe(const PagePlan &plan) {
        Json models = Json::object();
        for (const auto &region : plan.regions) {
            for (auto part : std::views::split(region.profile, '+')) {
                const std::string name(part.begin(), part.end());
                models[name] = digest(name);
            }
        }
        return models;
    }
};

export enum class Fallback { off, script, osd, osd_migne };

export Fallback fallback_policy(std::string_view name) {
    if (name == "off") {
        return Fallback::off;
    }
    if (name == "script") {
        return Fallback::script;
    }
    if (name == "osd") {
        return Fallback::osd;
    }
    if (name == "osd-migne") {
        return Fallback::osd_migne;
    }
    throw std::invalid_argument("--fallback aceita off, script, osd ou osd-migne");
}

export bool uses_osd(Fallback policy) {
    return policy == Fallback::osd || policy == Fallback::osd_migne;
}

export std::string script_profile(const std::string &script) {
    static const std::map<std::string, std::string> profiles{
        {"Latin", "migne"}, {"Greek", "migne"}, {"Cyrillic", "Cyrillic"},
        {"Arabic", "ara"}, {"Armenian", "hye-calfa-n"}, {"Hebrew", "heb"},
        {"Syriac", "syr"}, {"Georgian", "kat"}, {"Ethiopic", "Ethiopic"},
        {"Coptic", "cop"}};
    auto it = profiles.find(script);
    return it == profiles.end() ? std::string{} : it->second;
}

export std::string osd_profile(const ScriptDetection &hit, Fallback policy,
                              std::size_t lines = 1) {
    if (!uses_osd(policy)) {
        return {};
    }
    // Experimental score thresholds, not probabilities. Latin and Greek
    // share a trained model, so confusion between them is less costly.
    const bool grecolatin = hit.script == "Greek" || hit.script == "Latin";
    const auto threshold = grecolatin && lines >= 3 ? 1.25F : 2.0F;
    if (hit.confidence >= threshold && !hit.script.empty() && hit.script != "Common" &&
        hit.script != "Unknown") {
        return script_profile(hit.script);
    }
    return policy == Fallback::osd_migne ? "migne" : "";
}

export std::string replace_chu(const std::string &profile) {
    std::string result;
    std::set<std::string> seen;
    for (auto part : std::views::split(profile, '+')) {
        std::string name(part.begin(), part.end());
        if (name == "chu") {
            name = "Cyrillic";
        }
        if (seen.insert(name).second) {
            if (!result.empty()) {
                result += '+';
            }
            result += name;
        }
    }
    return result;
}

namespace {
Json resolve(PreparedPage &input, Models &models, Fallback policy) {
    Json decisions = Json::array();
    if (policy == Fallback::off) {
        return decisions;
    }
    std::optional<ScriptDetector> detector;
    std::map<int, ScriptDetection> by_block;
    auto &plan = input.plan;
    std::set<int> classified;
    for (const auto &r : plan.regions) {
        if (!r.profile.empty()) {
            classified.insert(r.block);
        }
    }
    for (auto &r : plan.regions) {
        Json record{{"first", r.first}, {"last", r.last}, {"requested", r.profile}};
        if (r.profile.empty() && uses_osd(policy)) {
            const bool whole = !classified.contains(r.block);
            const auto &block = plan.geometry.blocks.at(r.block - 1);
            const auto box = whole ? block.box : r.box;
            const auto lines = whole ? block.lines.size() : std::size_t{1};
            ScriptDetection hit;
            if (!models.digest("osd").empty()) {
                if (!detector) {
                    detector.emplace(input.bytes);
                }
                if (whole && by_block.contains(r.block)) {
                    hit = by_block.at(r.block);
                } else {
                    hit = detector->detect(box);
                    if (whole) {
                        by_block.emplace(r.block, hit);
                    }
                }
            }
            const auto chosen = osd_profile(hit, policy, lines);
            if (!chosen.empty() && !models.digest(chosen).empty()) {
                r.profile = chosen;
            }
            record["scope"] = whole ? "block" : "line";
            record["bbox_xywh_px"] = Json::array({box.left, box.top, box.width, box.height});
            record["osd"] = {{"script", hit.script}, {"confidence", hit.confidence},
                             {"orientation", hit.orientation}};
            record["reason"] = r.profile.empty() ? "unresolved" :
                osd_profile(hit, Fallback::osd, lines).empty() ? "default_migne" : "osd";
        } else if (r.profile.contains("chu") && models.digest("chu").empty() &&
                   !models.digest("Cyrillic").empty()) {
            r.profile = replace_chu(r.profile);
            record["reason"] = "script";
        } else {
            continue;
        }
        record["effective"] = r.profile;
        decisions.push_back(std::move(record));
    }
    return decisions;
}
}

export bool cached_result(const fs::path &dest, const Json &fingerprint, Json &result) {
    const auto data = dest / "page.json";
    const auto draft = dest / "draft.xml";
    result["json"] = data.string();
    if (fs::exists(dest)) {
        const auto cached = Json::parse(read(data));
        if (cached.at("inputs") != fingerprint || !cached.at("blocks").is_array() ||
            (!cached.at("draft_sha256").is_null() &&
             cached.at("draft_sha256") != sha256_hex(read(draft)))) {
            throw std::runtime_error("Resultado inconsistente: " + dest.string());
        }
        result.update(cached.at("summary"));
        if (!cached.at("draft_sha256").is_null()) {
            result["xml"] = draft.string();
        }
        result["reused"] = true;
        return true;
    }

    return false;
}

export Json publish_page(const fs::path &dest, Json result, const Json &fingerprint,
                         ReconstructedPage &page, const std::string &xml,
                         const Json &audit = nullptr, const Json &split_audit = nullptr,
                         const Json &rescan = nullptr) {
    const auto output = dest.parent_path();
    const auto draft = dest / "draft.xml";
    const bool available = result.at("editorial") == "available";
    if (available && split_audit.is_null()) {
        apply_editorial_lines(page, xml, true, true);
    }
    std::map<std::string, int> statuses;
    for (const auto &r : page.readings) {
        ++statuses[r.status];
    }
    const bool has_text = statuses.contains("ok");
    const bool review = !rescan.is_null() || !split_audit.is_null() || !has_text || page.needs_review() || !available ||
                        result.contains("fallback") || (!audit.is_null() &&
                        (audit.at("review") != 0 || audit.value("accepted_script", 0) != 0));
    Json summary{{"status", !has_text ? "no_text" : review ? "review" : "ok"},
                 {"line_status", statuses}, {"blocks", page.geometry.blocks.size()},
                 {"typed", std::ranges::count_if(page.geometry.blocks, [](const auto &b) {
                      return b.tipo != "outro";
                  })}};
    const auto text = has_text ? write_page_xml(page.geometry) : std::string{};
    if (has_text) {
        result["xml"] = draft.string();
    }
    auto payload = Json::parse(page_json(page));
    if (!audit.is_null()) {
        payload["reclassification"] = audit;
        summary["reclassification"] = audit;
        summary["reclassification"].erase("groups");
    }
    if (!split_audit.is_null()) {
        payload["editorial_split"] = split_audit;
        auto &compact = summary["editorial_split"];
        compact = {{"status", split_audit.at("status")}, {"source_id", split_audit.at("source_id")}};
        if (split_audit.at("status") == "split") {
            const auto &selected = split_audit.at("header").at("selected");
            compact["header_profile"] = selected.at("profile");
            compact["header_score"] = selected.at("score");
            compact["body_changed"] = split_audit.at("body").at("changed");
        }
    }
    if (!rescan.is_null()) {
        payload["osd_rescan"] = rescan;
        summary["osd_rescan"] = rescan;
        summary["osd_rescan"].erase("groups");
    }
    payload["needs_review"] = review;
    payload["inputs"] = fingerprint;
    payload["summary"] = summary;
    payload["draft_sha256"] = has_text ? Json(sha256_hex(text)) : Json(nullptr);
    fs::create_directories(output);
    const auto temp = output / std::format(".partial-{}", std::random_device{}());
    if (!fs::create_directory(temp)) {
        throw std::runtime_error("Falha criando saída temporária");
    }
    if (has_text) {
        write(temp / "draft.xml", text);
    }
    write(temp / "page.json", payload.dump());
    fs::rename(temp, dest);
    result.update(summary);
    result["reused"] = false;
    return result;
}

export Json process(PreparedPage input, const fs::path &reference, bool ambiguous,
                    Models &models, const fs::path &output, Fallback policy = Fallback::off) {
    const auto decisions = resolve(input, models, policy);
    const auto weights = models.describe(input.plan);
    std::vector<std::string> missing;
    for (auto it = weights.begin(); it != weights.end(); ++it) {
        if (it.value() == "") {
            missing.push_back(it.key());
        }
    }
    std::map<std::string, int> profiles;
    for (const auto &region : input.plan.regions) {
        ++profiles[region.profile.empty() ? "und" : region.profile];
    }
    std::string editorial = ambiguous ? "ambiguous" : "absent";
    std::string xml;
    if (!reference.empty()) {
        xml = read(reference);
        try {
            editorial_sources(xml, true);
            editorial = "available";
        } catch (const NoEditorialBlocks &) {
            editorial = "no_blocks";
        } catch (const std::invalid_argument &) {
            editorial = "invalid";
        }
    }
    Json fingerprint{{"schema", "ocr-volume-v1"}, {"engine", tesseract_version()},
                     {"png", input.png_sha256}, {"classification", input.classification_key},
                     {"layout", input.layout_sha256}, {"ranges", input.ranges_sha256},
                     {"models", weights}, {"editorial", editorial}, {"reference", sha256_hex(xml)}};
    // Only invalidate previous drafts that could have used a tiny crop,
    // including single-line retries inside an otherwise normal block.
    if (std::ranges::any_of(input.plan.targets, [&](const auto &target) {
            return too_small_for_ocr(input.plan.geometry.blocks.at(target.block)
                                         .lines.at(target.line).box);
        })) {
        fingerprint["min_crop_px"] = 3;
    }
    Json result{{"status", missing.empty() ? "ready" : "missing_model"},
                {"image", input.image}, {"png_sha256", input.png_sha256},
                {"profiles", profiles}, {"missing_models", missing}, {"editorial", editorial},
                {"reference", reference.string()}, {"lines", input.plan.targets.size()}};
    if (!decisions.empty()) {
        fingerprint["fallback"] = decisions;
        if (uses_osd(policy)) {
            fingerprint["osd_sha256"] = models.digest("osd");
        }
        result["fallback_regions"] = decisions.size();
        result["classification_missing"] = input.classification_key.empty();
        std::map<std::string, int> reasons;
        for (const auto &item : decisions) {
            ++reasons[item.at("reason").get<std::string>()];
        }
        result["fallback"] = reasons;
    }
    if (output.empty()) {
        return result;
    }

    const auto dest = output / sha256_hex(fingerprint.dump());
    if (cached_result(dest, fingerprint, result)) {
        return result;
    }
    auto page = recognize_prepared(std::move(input));
    return publish_page(dest, std::move(result), fingerprint, page, xml);
}
}
