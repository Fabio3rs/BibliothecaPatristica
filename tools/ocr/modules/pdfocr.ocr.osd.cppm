export module pdfocr.ocr.osd;

import std;
import tesseract;
import leptonica;
import pdfocr.ocr.cache_digest;

namespace pdfocr::ocr::osd {

struct PixDeleter {
    void operator()(Pix *pix) const noexcept { pixDestroy(&pix); }
};
export using Image = std::unique_ptr<Pix, PixDeleter>;

export struct Detection {
    bool ok = false;
    std::string script;
    float script_confidence = 0;
    int orientation = 0;
    float orientation_confidence = 0;
};

export std::string read_bytes(const std::filesystem::path &path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        throw std::runtime_error("Arquivo ausente: " + path.string());
    }
    return {std::istreambuf_iterator<char>(in), {}};
}

// O OSD original separa Fraktur de Latin por propriedade de fonte.
export std::string canonical_script(std::string_view script) {
    return std::string(script == "Fraktur" ? "Latin" : script);
}

export Image decode(std::string_view png) {
    return Image(pixReadMemPng(
        reinterpret_cast<const unsigned char *>(png.data()), png.size()));
}

export Image crop(Pix *page, int x, int y, int w, int h) {
    auto destroy = [](BOX *box) { boxDestroy(&box); };
    std::unique_ptr<BOX, decltype(destroy)> box(boxCreate(x, y, w, h), destroy);
    Image result(box ? pixClipRectangle(page, box.get(), nullptr) : nullptr);
    if (!result) {
        throw std::runtime_error("Recorte inválido");
    }
    return result;
}

export Image rotate(Pix *image, int quarters) {
    return Image(quarters == 0 ? pixClone(image)
                               : pixRotateOrth(image, quarters));
}

export std::string engine_version() {
    std::unique_ptr<char, void (*)(void *)> leptonica(
        getLeptonicaVersion(), [](void *p) { lept_free(p); });
    return std::format("tesseract {}; {}", tesseract::TessBaseAPI::Version(),
                       leptonica.get());
}

// Um motor por modelo e por worker. O diretório é explícito, sem recorrer ao
// tessdata do sistema, e o SHA-256 identifica o arquivo carregado.
export class Engine {
    tesseract::TessBaseAPI api;
    std::string digest;

  public:
    Engine(const std::filesystem::path &tessdata, int min_characters)
        : digest(sha256_hex(read_bytes(tessdata / "osd.traineddata"))) {
        if (api.Init(tessdata.c_str(), "osd", tesseract::OEM_TESSERACT_ONLY) !=
            0) {
            throw std::runtime_error("OSD não carregou: " + tessdata.string());
        }
        api.SetPageSegMode(tesseract::PSM_OSD_ONLY);
        if (!api.SetVariable("min_characters_to_try",
                             std::to_string(min_characters).c_str())) {
            throw std::runtime_error(
                "Parâmetro min_characters_to_try recusado");
        }
        api.SetVariable("debug_file", "/dev/null");
    }

    const std::string &sha256() const { return digest; }

    Detection detect(Pix *image) {
        // Recortes diminutos já derrubaram o Tesseract 5.3.4 neste projeto.
        if (pixGetWidth(image) < 3 || pixGetHeight(image) < 3) {
            return {};
        }
        api.SetImage(image);
        Detection result;
        const char *script = nullptr;
        result.ok = api.DetectOrientationScript(
                        &result.orientation, &result.orientation_confidence,
                        &script, &result.script_confidence) &&
                    script;
        if (result.ok) {
            result.script = script;
        }
        api.Clear();
        return result;
    }
};
} // namespace pdfocr::ocr::osd
