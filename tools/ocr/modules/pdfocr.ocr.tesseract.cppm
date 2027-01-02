export module pdfocr.ocr.tesseract;

import std;
import tesseract;
import leptonica;
import pdfocr.ocr.layout;

namespace pdfocr::ocr {

export struct Recognition {
    std::string tsv;
    std::optional<std::string> hocr;
    std::optional<std::string> text;
};

namespace {
struct PixDeleter {
    void operator()(Pix *pix) const noexcept { pixDestroy(&pix); }
};

Recognition recognize(Pix *image, const char *input_name, bool with_hocr,
                      const std::string *raw_profile = nullptr) {
    if (!image) {
        throw std::runtime_error("Cannot load image");
    }

    tesseract::TessBaseAPI api;
    const int status = raw_profile
        ? api.Init(nullptr, raw_profile->c_str(), tesseract::OEM_LSTM_ONLY)
        : api.Init(nullptr, "eng");
    if (status != 0) {
        throw std::runtime_error("Cannot initialize Tesseract");
    }
    if (raw_profile) {
        std::vector<std::string> loaded;
        api.GetLoadedLanguagesAsVector(&loaded);
        for (auto code : std::views::split(std::string_view(*raw_profile), '+')) {
            if (std::ranges::find(loaded, std::string_view(code)) == loaded.end()) {
                throw std::runtime_error("Perfil Tesseract indisponível: " + *raw_profile);
            }
        }
    }
    api.SetPageSegMode(tesseract::PSM_AUTO);
    if (input_name) {
        api.SetInputName(input_name);
    }
    api.SetImage(image);
    if (api.Recognize(nullptr) != 0) {
        throw std::runtime_error("OCR failed");
    }

    std::unique_ptr<char[]> tsv{api.GetTSVText(0)};
    if (!tsv) {
        throw std::runtime_error("Cannot extract TSV");
    }
    Recognition result{tsv.get(), std::nullopt, std::nullopt};
    if (with_hocr) {
        std::unique_ptr<char[]> hocr{api.GetHOCRText(0)};
        if (!hocr) {
            throw std::runtime_error("Cannot extract hOCR");
        }
        result.hocr.emplace(hocr.get());
    }
    if (raw_profile) {
        std::unique_ptr<char[]> text{api.GetUTF8Text()};
        if (!text) {
            throw std::runtime_error("Falha ao extrair texto UTF-8");
        }
        result.text.emplace(text.get());
    }
    return result;
}
}

export Recognition recognize_file(const std::filesystem::path &path) {
    const std::unique_ptr<Pix, PixDeleter> image{pixRead(path.c_str())};
    return recognize(image.get(), path.c_str(), true);
}

export Recognition recognize_raw_file(const std::filesystem::path &path,
                                      const std::string &profile = "lat") {
    if (profile.empty()) {
        throw std::invalid_argument("Perfil Tesseract vazio");
    }
    const std::unique_ptr<Pix, PixDeleter> image{pixRead(path.c_str())};
    return recognize(image.get(), path.c_str(), false, &profile);
}

export Recognition recognize_png(std::string_view png) {
    const auto *bytes = reinterpret_cast<const unsigned char *>(png.data());
    const std::unique_ptr<Pix, PixDeleter> image{pixReadMemPng(bytes, png.size())};
    return recognize(image.get(), nullptr, false);
}

// A 34 x 2 punctuation crop triggered a native crash during multilingual
// recognition in Tesseract 5.3.4. Preserve the box for review instead.
export bool too_small_for_ocr(Box box) {
    return box.width < 3 || box.height < 3;
}

export struct ScriptDetection {
    std::string script;
    float confidence = 0;
    int orientation = 0;
};

export class ScriptDetector {
    tesseract::TessBaseAPI engine;
    std::unique_ptr<Pix, PixDeleter> image;

  public:
    explicit ScriptDetector(std::string_view png)
        : image(pixReadMemPng(reinterpret_cast<const unsigned char *>(png.data()), png.size())) {
        if (!image || engine.Init(nullptr, "osd", tesseract::OEM_TESSERACT_ONLY) != 0) {
            throw std::runtime_error("Não foi possível inicializar o OSD");
        }
    }

    ScriptDetection detect(Box region) {
        if (too_small_for_ocr(region)) {
            return {};
        }
        auto destroy = [](BOX *box) { boxDestroy(&box); };
        std::unique_ptr<BOX, decltype(destroy)> box(
            boxCreate(region.left, region.top, region.width, region.height), destroy);
        std::unique_ptr<Pix, PixDeleter> crop(
            box ? pixClipRectangle(image.get(), box.get(), nullptr) : nullptr);
        if (!crop) {
            throw std::runtime_error("Recorte inválido para OSD");
        }
        engine.SetImage(crop.get());
        ScriptDetection result;
        const char *script = nullptr;
        float orientation_confidence = 0;
        if (engine.DetectOrientationScript(&result.orientation, &orientation_confidence,
                                           &script, &result.confidence) && script) {
            result.script = script;
        }
        return result;
    }
};

export class TesseractPage {
    std::unique_ptr<Pix, PixDeleter> image;
    std::map<std::string, std::unique_ptr<tesseract::TessBaseAPI>> profiles;

  public:
    explicit TesseractPage(std::string_view png)
        : image(pixReadMemPng(reinterpret_cast<const unsigned char *>(png.data()),
                              png.size())) {
        if (!image) {
            throw std::runtime_error("Não foi possível abrir a imagem");
        }
    }

    int width() const { return pixGetWidth(image.get()); }
    int height() const { return pixGetHeight(image.get()); }
    std::string layout_tsv() const {
        return recognize(image.get(), nullptr, false).tsv;
    }

    std::string recognize_region(Box box, const std::string &profile, bool single_line,
                                 std::string *tsv_out = nullptr) {
        if (box.left < 0 || box.top < 0 || box.width <= 0 || box.height <= 0 ||
            box.left > width() - box.width || box.top > height() - box.height) {
            throw std::runtime_error("Região fora da imagem");
        }

        if (too_small_for_ocr(box)) {
            throw std::invalid_argument("Recorte menor que três pixels em um dos eixos");
        }
        auto [it, inserted] = profiles.try_emplace(profile);
        auto &api = it->second;
        if (inserted) {
            auto instance = std::make_unique<tesseract::TessBaseAPI>();
            if (instance->Init(nullptr, profile.c_str(), tesseract::OEM_LSTM_ONLY) == 0) {
                std::vector<std::string> loaded;
                instance->GetLoadedLanguagesAsVector(&loaded);
                auto requested = std::views::split(std::string_view(profile), '+');
                if (std::ranges::all_of(requested, [&](auto code) {
                        return std::ranges::find(loaded, std::string_view(code)) != loaded.end();
                    })) {
                    instance->SetImage(image.get());
                    api = std::move(instance);
                }
            }
        }
        if (!api) {
            throw std::runtime_error("Perfil Tesseract indisponível: " + profile);
        }

        api->SetPageSegMode(single_line ? tesseract::PSM_SINGLE_LINE
                                       : tesseract::PSM_SINGLE_BLOCK);
        api->SetRectangle(box.left, box.top, box.width, box.height);
        if (api->Recognize(nullptr) != 0) {
            throw std::runtime_error("Falha no reconhecimento da região");
        }
        std::unique_ptr<char[]> text{api->GetUTF8Text()};
        if (!text) {
            throw std::runtime_error("Falha ao extrair texto UTF-8");
        }
        if (tsv_out) {
            std::unique_ptr<char[]> tsv{api->GetTSVText(0)};
            if (!tsv) {
                throw std::runtime_error("Falha ao extrair TSV regional");
            }
            *tsv_out = tsv.get();
        }
        return text.get();
    }
};

export std::string_view tesseract_version() {
    return tesseract::TessBaseAPI::Version();
}

}
