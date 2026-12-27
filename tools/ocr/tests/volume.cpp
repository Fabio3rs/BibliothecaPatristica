#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import pdfocr.ocr.volume;
import pdfocr.ocr.editorial;
import pdfocr.ocr.tesseract;

using namespace pdfocr::ocr;
namespace fs = std::filesystem;

int main() try {
    using volume::Fallback;
    using volume::osd_profile;
    if (volume::replace_chu("fra+chu+migne") != "fra+Cyrillic+migne" ||
        volume::replace_chu("Cyrillic+chu") != "Cyrillic" ||
        osd_profile({"Greek", 3}, Fallback::osd) != "migne" ||
        osd_profile({"Latin", 3}, Fallback::osd) != "migne" ||
        osd_profile({"Latin", 1.4F}, Fallback::osd, 3) != "migne" ||
        !osd_profile({"Latin", 1.4F}, Fallback::osd).empty() ||
        osd_profile({"Cyrillic", 4}, Fallback::osd_migne) != "Cyrillic" ||
        osd_profile({"Arabic", 3}, Fallback::osd) != "ara" ||
        !osd_profile({"Latin", 1}, Fallback::osd).empty() ||
        !osd_profile({"Greek", 8}, Fallback::script).empty() ||
        !osd_profile({"Han", 8}, Fallback::osd_migne).empty() ||
        osd_profile({}, Fallback::osd_migne) != "migne") {
        throw std::runtime_error("Erro na escolha do perfil alternativo");
    }
    const std::vector<fs::path> files{"alternate-007.txt", "PO023-007.txt"};
    if (volume::select_file(files, "PO023", 7) != files[1] ||
        !volume::select_file(files, "PO002", 7).empty() ||
        volume::select_file({files[0]}, "PO023", 7) != files[0] ||
        !volume::select_file({}, "PO023", 7).empty()) {
        throw std::runtime_error("Resolução incorreta da referência por página");
    }
    try {
        editorial_sources(R"(<pagina estado="vazio" tipo="capa_ou_guarda"/>)", true);
        throw std::runtime_error("Capa sem bloco aceita como referência");
    } catch (const NoEditorialBlocks &) {
    }
    try {
        editorial_sources("<pagina>", true);
        throw std::runtime_error("XML inválido aceito");
    } catch (const NoEditorialBlocks &) {
        throw std::runtime_error("XML inválido classificado como capa");
    } catch (const std::invalid_argument &) {
    }
    return 0;
} catch (const std::exception &error) {
    std::println(stderr, "{}", error.what());
    return 1;
}
