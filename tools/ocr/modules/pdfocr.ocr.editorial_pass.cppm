export module pdfocr.ocr.editorial_pass;

import std;
import openai;
import pdfocr.ocr.editorial;
import pdfocr.ocr.editorial_split;
import pdfocr.ocr.reclassify;
import pdfocr.ocr.reconstruction;
import pdfocr.ocr.regions;
import pdfocr.ocr.tesseract;
import pdfocr.ocr.tsv;

namespace pdfocr::ocr::split {
namespace {
using J = openai::Json;

struct Replacement {
    std::optional<LineReading> heading;
    std::vector<LineReading> body;
};

retry::Bounds rect(Box b) {
    return {b.left, b.top, b.width, b.height};
}

Box bounds(std::span<const EditorialLine> lines) {
    auto box = lines.front().box;
    for (auto &line : lines) {
        auto b = line.box;
        auto right = std::max(box.left + box.width, b.left + b.width);
        auto bottom = std::max(box.top + box.height, b.top + b.height);
        box.left = std::min(box.left, b.left);
        box.top = std::min(box.top, b.top);
        box.width = right - box.left;
        box.height = bottom - box.top;
    }
    return box;
}
J header(TesseractPage &ocr, const EditorialBlock &block, const EditorialSource &ref, Replacement &replacement) {
    auto &line = block.lines.front();
    auto b = line.box;
    double before = split::score(line.text, ref.text), best = before;
    J audit = {{"before", line.text}, {"reference", ref.text}, {"old_score", before}, {"trials", J::array()}};
    for (int margin : {0, 2, 4, 8, 12, 16}) {
        int l = std::max(0, b.left - margin), t = std::max(0, b.top - margin);
        Box roi{l, t, std::min(ocr.width(), b.left + b.width + margin) - l,
                std::min(block.lines[1].box.top, b.top + b.height + margin) - t};
        if (roi.height < b.height) {
            continue;
        }
        for (std::string profile : {"fra", "fra+migne", "migne"}) {
            std::string tsv;
            auto text = ocr.recognize_region(roi, profile, true, &tsv);
            while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) {
                text.pop_back();
            }
            LineReading reading{};
            reading.ocr_box = roi;
            reading.psm = 7;
            reading.status = "ok";
            reading.profile = profile;
            double sum = 0;
            int n = 0;
            for (auto &word : read_tsv_lossless(tsv, ocr.width(), ocr.height(), rect(roi))) {
                if (word.level != 5 || word.text.empty()) {
                    continue;
                }
                reading.words.push_back({std::string(word.text), {word.left, word.top, word.width, word.height},
                                         word.confidence});
                if (word.confidence >= 0) {
                    sum += word.confidence;
                    ++n;
                }
            }
            auto score = split::score(text, ref.text);
            auto conf = n ? sum / n : 0.;
            auto &trials = audit["trials"];
            trials.push_back({{"profile", profile},
                              {"roi_xywh", rect(roi)},
                              {"text", text},
                              {"score", score},
                              {"confidence", conf}});
            if (n && split::latin(text) && !text.contains('\n') && split::improved(before, score) &&
                (score > best ||
                 (score == best && conf > audit.at("selected").at("confidence").get<double>()))) {
                best = score;
                replacement.heading = std::move(reading);
                audit["selected"] = trials.back();
            }
        }
    }
    if (!audit.contains("selected") && before >= .85 && split::latin(line.text)) {
        audit["selected"] = {{"profile", "unchanged"}, {"score", before}, {"text", line.text}};
    }
    return audit;
}

J body(TesseractPage &ocr, EditorialBlock &block, size_t n, const EditorialSource &ref, Replacement &replacement) {
    auto lines = std::span(block.lines).subspan(1, n);
    auto box = bounds(lines);
    PagePlan plan{{ocr.width(), ocr.height()}};
    plan.geometry.blocks.push_back({block.zone, block.source_block, box, {}});
    std::string old;
    for (auto &line : lines) {
        old += line.text + "\n";
        plan.targets.push_back({0, plan.targets.size(), line.source_line, {"syr"}, false});
        auto &copy = plan.geometry.blocks[0].lines.emplace_back(line);
        copy.text.clear();
    }
    plan.regions.push_back({1, int(n), 1, box, "syr"});
    auto page = reconstruct_page(std::move(plan), ocr);
    auto text = page_text(page);
    auto before = retry::support(retry::letters(old), ref.letters);
    auto after = retry::support(retry::letters(text), ref.letters);
    double sum = 0;
    int words = 0;
    bool complete = true;
    for (auto &r : page.readings) {
        complete &= r.status == "ok" && !r.words.empty();
        for (auto &w : r.words) {
            if (w.confidence >= 0) {
                sum += w.confidence;
                ++words;
            }
        }
    }
    auto ev = retry::inspect(retry::letters(text));
    auto conf = words ? sum / words : 0.;
    bool use = complete && ev.dominant() && ev.script == "Syriac" && conf >= 50 && after >= .10 &&
               after > before + .02 && retry::letters(text).size() * 4 >= retry::letters(old).size() * 3;
    if (use) {
        replacement.body = std::move(page.readings);
        for (size_t i = 0; i < n; ++i) {
            lines[i].text = page.geometry.blocks[0].lines[i].text;
        }
    }
    return {{"roi_xywh", rect(box)}, {"before", old},      {"candidate", text},    {"old_support", before},
            {"support", after},      {"confidence", conf}, {"complete", complete}, {"changed", use}};
}

// A split changes block indices but never the sequence of physical lines.
void remap(ReconstructedPage &page, size_t first, Replacement replacement) {
    size_t pos = 0;
    for (size_t b = 0; b < page.geometry.blocks.size(); ++b) {
        auto &block = page.geometry.blocks[b];
        for (size_t l = 0; l < block.lines.size(); ++l, ++pos) {
            auto &reading = page.readings.at(pos);
            auto target = reading.target;
            target.block = b;
            target.line = l;
            if (b == first && replacement.heading) {
                reading = std::move(*replacement.heading);
            } else if (b == first + 1 && !replacement.body.empty()) {
                reading = std::move(replacement.body.at(l));
            }
            reading.target = std::move(target);
        }
    }
    if (pos != page.readings.size()) {
        throw std::runtime_error("Divisão editorial perdeu linhas");
    }
}

void mark(EditorialBlock &part, const std::string &status) {
    part.editorial_status = status;
    part.editorial_source = 0;
    part.text_support = 0;
    part.proximity.reset();
    part.editorial_continuation = true;
    for (auto &line : part.lines) {
        // Preserve the alignment fields without carrying over the old transcription's score.
        line.alignment = 0.0;
        line.reference_span.reset();
        line.aligned = false;
        line.contextual = false;
        line.candidate_block = 0;
        line.candidate_type.clear();
        line.candidate_proximity.reset();
    }
}
}

// The standalone pilot needs only the layout. ocr-volume also keeps physical word readings.
export openai::Json apply(ReconstructedPage &page, const openai::Json &data, const std::string &xml,
                          const std::function<std::string_view()> &load_png) {
    openai::Json result = {{"status", "no_match"}};
    auto &layout = page.geometry;
    auto refs = split::merge_headers(editorial_sources(xml, true));
    for (size_t k = 0; k + 1 < refs.size(); ++k) {
        const auto &head = refs[k];
        size_t next = k + 1;
        while (next < refs.size() && refs[next].type == "nota_marginal") {
            ++next;
        }
        if (next == refs.size()) {
            break;
        }
        auto main = refs[next];
        main.letters = split::evidence(main.text);
        auto ev = retry::inspect(main.letters);
        if (head.type != "cabecalho" || !head.box || !split::latin(head.text) ||
            main.type != "texto_principal" || !main.box || ev.script != "Syriac" || !ev.dominant()) {
            continue;
        }
        for (size_t i = 0; i < layout.blocks.size(); ++i) {
            auto &block = layout.blocks[i];
            if (block.lines.size() < 2 || block.tipo == "cabecalho" ||
                !split::near(block.lines[0].box, *head.box, layout.width, layout.height, 25)) {
                continue;
            }
            const auto &lines = data.at("blocks").at(i).at("lines");
            auto &group = lines[0].at("ocr_bbox");
            if (group.is_null() || lines[0].at("psm") != 6) {
                continue;
            }
            size_t n = 0;
            for (size_t j = 1; j < block.lines.size(); ++j) {
                if (lines[j].at("ocr_bbox") != group ||
                    !split::near(block.lines[j].box, *main.box, layout.width, layout.height, 20)) {
                    break;
                }
                ++n;
            }
            if (!n) {
                continue;
            }
            TesseractPage ocr(load_png());
            if (ocr.width() != layout.width || ocr.height() != layout.height) {
                throw std::runtime_error("Raster divergente");
            }
            Replacement replacement;
            result["header"] = header(ocr, block, head, replacement);
            result["source_id"] = lines[0].at("source_id");
            result["llm_header_box"] = *head.box;
            result["physical_xywh"] = rect(block.lines[0].box);
            if (!result.at("header").contains("selected")) {
                result["status"] = "insufficient_text";
                continue;
            }
            result["body"] = body(ocr, block, n, main, replacement);
            auto title = block;
            title.lines.resize(1);
            title.box = title.lines.front().box;
            title.tipo = head.type;
            title.script = "latino";
            title.lines[0].text = result.at("header").at("selected").at("text").get<std::string>();
            mark(title, "split_header");
            title.editorial_continuation = block.editorial_continuation;
            block.lines.erase(block.lines.begin());
            block.editorial_continuation = true;
            block.editorial_status = "unresolved";
            block.editorial_source = 0;
            block.text_support = 0;
            block.proximity.reset();
            block.box = bounds(block.lines);
            // Do not relabel untested lines beyond this OCR group.
            if (result.at("body").at("changed") == true && n < block.lines.size()) {
                auto tail = block;
                tail.lines.erase(tail.lines.begin(), tail.lines.begin() + n);
                tail.box = bounds(tail.lines);
                block.lines.resize(n);
                block.box = bounds(block.lines);
                block.script = "siriaco";
                block.tipo = main.type;
                mark(block, "split_body");
                layout.blocks.insert(layout.blocks.begin() + i + 1, std::move(tail));
            } else if (result.at("body").at("changed") == true) {
                block.script = "siriaco";
                block.tipo = main.type;
                mark(block, "split_body");
            }
            layout.blocks.insert(layout.blocks.begin() + i, std::move(title));
            if (!page.readings.empty()) {
                remap(page, i, std::move(replacement));
            }
            result["status"] = "split";
            return result;
        }
    }
    return result;
}
}
