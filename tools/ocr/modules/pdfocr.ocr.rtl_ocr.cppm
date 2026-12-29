export module pdfocr.ocr.rtl_ocr;
import std;
import openai;
import leptonica;
import tesseract;
import pdfocr.ocr.page;
import pdfocr.ocr.tsv;
import pdfocr.ocr.regions;
import pdfocr.ocr.reclassify;
import pdfocr.ocr.retry_benchmark;
import pdfocr.ocr.tesseract;

namespace pdfocr::ocr::rtl {
using J = openai::Json;
struct Destroy {
    void operator()(Pix *p) const {
        pixDestroy(&p);
    }
};
using Image = std::unique_ptr<Pix, Destroy>;
using Api = tesseract::TessBaseAPI;
using Rect = std::array<int, 4>;
Image checked(Pix *p) {
    if (!p) {
        throw std::runtime_error("Falha na imagem");
    }
    return Image(p);
}
std::string copy_text(char *s) {
    std::unique_ptr<char[]> owner(s);
    return s ? s : "";
}
struct Engines {
    std::map<std::string, std::unique_ptr<Api>> profiles;
    Api &get(const std::string &profile) {
        auto &api = profiles[profile];
        if (!api) {
            api = std::make_unique<Api>();
            if (api->Init(nullptr, profile.c_str(), tesseract::OEM_LSTM_ONLY)) {
                throw std::runtime_error("Perfil ausente: " + profile);
            }
            std::vector<std::string> loaded;
            api->GetLoadedLanguagesAsVector(&loaded);
            for (auto name : std::views::split(profile, '+')) {
                if (!std::ranges::contains(loaded, std::string_view(name))) {
                    throw std::runtime_error("Perfil incompleto");
                }
            }
        }
        return *api;
    }
};

J reconstruct(const J &g, const PreparedPage &page, const std::string &raw, const std::string &tsv,
              Rect roi) {
    J out = {{"native", raw}};
    auto [x, y, w, h] = roi;
    std::vector<std::pair<int, std::string>> words;
    std::string order, rtl;
    auto flush = [&] {
        std::stable_sort(words.begin(), words.end(), [](auto &a, auto &b) { return a.first > b.first; });
        for (auto &[left, word] : words) {
            rtl += word + " ";
        }
        words.clear();
    };
    size_t count = 0;
    for (auto &node : read_tsv_lossless(tsv, page.plan.geometry.width, page.plan.geometry.height, roi)) {
        if (node.level == 4) {
            flush();
        }
        if (node.level == 5 && !node.text.empty()) {
            order += std::string(node.text) + " ";
            words.emplace_back(node.left, node.text);
            ++count;
        }
    }
    flush();
    out["tsv"] = order;
    out["rtl"] = rtl;
    PagePlan plan{page.plan.geometry};
    auto ids = g.at("lines").get<std::vector<int>>();
    for (auto &target : page.plan.targets) {
        auto &block = plan.geometry.blocks.at(target.block);
        // A source line split across columns has the same ID on both sides.
        auto &bounds = block.lines.at(target.line).box;
        if (target.split && Rect{bounds.left, bounds.top, bounds.width, bounds.height} != roi) {
            continue;
        }
        if (block.source_block == g.at("source_block_row") &&
            std::ranges::contains(ids, target.original_id)) {
            block.lines.at(target.line).text.clear();
            plan.targets.push_back(target);
        }
    }
    out["assignment"] = "geometry";
    if (plan.targets.empty() || plan.targets.size() != g.at("lines").size()) {
        return out;
    }
    for (size_t i = 0; i < plan.targets.size(); ++i) {
        if (plan.targets[i].original_id != g.at("lines").at(i) ||
            plan.targets[i].block != plan.targets.front().block) {
            return out;
        }
    }
    plan.regions.push_back({1,
                            int(plan.targets.size()),
                            int(plan.targets.front().block + 1),
                            {x, y, w, h},
                            g.at("tested_profile").get<std::string>()});
    auto result =
        reconstruct_page(std::move(plan), [&](Box, const std::string &, bool single, std::string *text) {
            if (single != (g.at("psm") == 7)) {
                return std::string{};
            }
            *text = tsv;
            return raw;
        });
    std::string value;
    size_t n = 0;
    out["assignment"] = "incomplete";
    for (auto &r : result.readings) {
        if (r.status != "ok" || r.words.empty()) {
            return out;
        }
        n += r.words.size();
        value += result.line(r.target).text + "\n";
    }
    if (n == count) {
        out["reconstructed"] = value;
        out["assignment"] = "ok";
    }
    return out;
}

void compare_forms(std::ostream &lines, const std::string &id, const J &forms, const std::u32string &ref) {
    auto letters = retry::letters(forms.at("native").get<std::string>());
    for (auto pos = forms.begin(); pos != forms.end(); ++pos) {
        if (pos.key() == "assignment") {
            continue;
        }
        auto seq = retry::letters(pos.value().get<std::string>());
        lines << id << '\t' << forms.at("assignment").get<std::string>() << '\t' << pos.key() << '\t'
              << (seq == letters) << '\t' << bench::overlap(seq, ref, 3) << '\n';
    }
}

export size_t replay(const std::vector<J> &groups, const std::filesystem::path &dir,
                     const std::filesystem::path &db, const std::filesystem::path &path) {
    std::ifstream input(path);
    std::ofstream lines(dir / "reconstruction.tsv"), results(dir / "forms.jsonl");
    lines.exceptions(std::ios::badbit | std::ios::failbit);
    results.exceptions(std::ios::badbit | std::ios::failbit);
    lines << "id\tassignment\tform\tsame_letters\ttrigram\n";
    std::map<std::string, const J *> index;
    for (auto &g : groups) {
        index.emplace(g.at("id").get<std::string>(), &g);
    }
    size_t n = 0;
    for (std::string line; std::getline(input, line);) {
        auto sample = J::parse(line);
        auto id = sample.at("id").get<std::string>();
        auto &g = *index.at(id);
        index.erase(id);
        auto page = prepare_page(g.at("image").get<std::string>(), db, {}, true, true);
        if (g.at("png_sha256") != J(page.png_sha256) || sample.at("sha256") != g.at("png_sha256") ||
            sample.at("bbox_xywh") != g.at("bbox_xywh") ||
            sample.at("forms").at("cached") != g.at("candidate").at("text")) {
            throw std::runtime_error("Amostra divergente " + id);
        }
        auto forms = reconstruct(g, page, sample.at("forms").at("native").get<std::string>(),
                                 sample.at("tsv").get<std::string>(), g.at("bbox_xywh").get<Rect>());
        forms["cached"] = g.at("candidate").at("text");
        forms["iterator"] = sample.at("forms").at("iterator");
        compare_forms(lines, id, forms, retry::letters(g.at("versions").at(0).at("text").get<std::string>()));
        results << J({{"id", id}, {"forms", forms}}).dump() << '\n';
        ++n;
    }
    if (!n || !input.eof()) {
        throw std::runtime_error("Amostras inválidas");
    }
    lines.close();
    results.close();
    return n;
}

export void run_sample(const std::vector<J> &groups, const std::filesystem::path &dir,
                       const std::filesystem::path &db) {
    Engines engines;
    std::ofstream models(dir / "model-comparison.tsv"), lines(dir / "reconstruction.tsv"),
        saved(dir / "samples.jsonl");
    for (auto *f : {&models, &lines, &saved}) {
        f->exceptions(std::ios::badbit | std::ios::failbit);
    }
    models << "id\tvariant\tprofile\tpsm\tconfidence\tletters\ttrigram\tlocal\n";
    lines << "id\tassignment\tform\tsame_letters\ttrigram\n";
    int num = 0;
    for (auto &g : groups) {
        auto id = g.at("id").get<std::string>(), profile = g.at("tested_profile").get<std::string>();
        auto page = prepare_page(g.at("image").get<std::string>(), db, {}, true, true);
        if (g.at("png_sha256") != J(page.png_sha256)) {
            throw std::runtime_error("PNG divergente " + id);
        }
        auto img = checked(
            pixReadMemPng(reinterpret_cast<const unsigned char *>(page.bytes.data()), page.bytes.size()));
        auto roi = g.at("bbox_xywh").get<Rect>();
        auto [x, y, w, h] = roi;
        int width = pixGetWidth(img.get()), height = pixGetHeight(img.get());
        if (x < 0 || y < 0 || w < 3 || h < 3 || w > width - x || h > height - y) {
            throw std::runtime_error("ROI inválida");
        }
        int psm = g.at("psm").get<int>();
        auto ref = retry::letters(g.at("versions").at(0).at("text").get<std::string>());
        J sample = {{"id", id},
                    {"image", page.image},
                    {"sha256", page.png_sha256},
                    {"bbox_xywh", roi},
                    {"engine", tesseract_version()}};
        auto run = [&](std::string name, std::string model, int mode, Pix *image, Rect box) {
            auto &api = engines.get(model);
            api.SetImage(image);
            api.SetPageSegMode(static_cast<tesseract::PageSegMode>(mode));
            api.SetRectangle(box[0], box[1], box[2], box[3]);
            if (api.Recognize(nullptr)) {
                throw std::runtime_error("Falha Tesseract " + id);
            }
            auto text = copy_text(api.GetUTF8Text());
            auto letters = retry::letters(text);
            auto conf = api.MeanTextConf();
            sample["runs"][name] = {{"text", text},
                                    {"confidence", conf},
                                    {"roi", box},
                                    {"size", {pixGetWidth(image), pixGetHeight(image)}}};
            models << id << '\t' << name << '\t' << model << '\t' << mode << '\t' << conf << '\t'
                   << letters.size() << '\t' << bench::overlap(letters, ref, 3) << '\t';
            if (letters.size() && ref.size() <= 8000000 / letters.size()) {
                models << bench::align(letters, ref).local;
            } else {
                models << "NA";
            }
            models << '\n';
            if (name == "baseline") {
                std::string iter;
                std::unique_ptr<tesseract::ResultIterator> it(api.GetIterator());
                if (it) {
                    do {
                        iter += copy_text(it->GetUTF8Text(tesseract::RIL_WORD)) + " ";
                    } while (it->Next(tesseract::RIL_WORD));
                }
                it.reset();
                auto tsv = copy_text(api.GetTSVText(0));
                auto forms = reconstruct(g, page, text, tsv, roi);
                forms["iterator"] = iter;
                forms["cached"] = g.at("candidate").at("text");
                compare_forms(lines, id, forms, ref);
                sample["forms"] = forms;
                sample["tsv"] = tsv;
            }
            api.Clear();
        };
        run("baseline", profile, psm, img.get(), roi);
        if (psm == 7) {
            run("raw_line", profile, 13, img.get(), roi);
            run("block", profile, 6, img.get(), roi);
        }
        run("mixed", profile + "+migne", psm, img.get(), roi);
        run("migne_first", "migne+" + profile, psm, img.get(), roi);
        int l = std::max(0, x - 8), t = std::max(0, y - 8);
        run("margin", profile, psm, img.get(),
            {l, t, std::min(x + w + 8, width) - l, std::min(y + h + 8, height) - t});
        auto destroy = [](BOX *p) { boxDestroy(&p); };
        std::unique_ptr<BOX, decltype(destroy)> box(boxCreate(x, y, w, h));
        auto crop = checked(box ? pixClipRectangle(img.get(), box.get(), nullptr) : nullptr);
        auto gray = checked(pixConvertTo8(crop.get(), 0));
        auto bin = checked(pixThresholdToBinary(gray.get(), 160));
        run("crop", profile, psm, crop.get(), {0, 0, w, h});
        run("binary160", profile, psm, bin.get(), {0, 0, w, h});
        auto large = checked(pixScaleToSize(crop.get(), w * 2, h * 2));
        run("double", profile, psm, large.get(), {0, 0, w * 2, h * 2});
        saved << sample.dump() << '\n';
        if (++num % 10 == 0) {
            std::println(std::cerr, "{} / {} regiões", num, groups.size());
        }
    }
    models.close();
    lines.close();
    saved.close();
}
} // namespace pdfocr::ocr::rtl
