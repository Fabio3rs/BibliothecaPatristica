module;

#include <openssl/sha.h>

export module pdfocr.ocr.cache_digest;

import std;

namespace pdfocr::ocr {
export std::string sha256_hex(std::string_view bytes) {
    unsigned char hash[SHA256_DIGEST_LENGTH];
    if (SHA256(reinterpret_cast<const unsigned char *>(bytes.data()),
               bytes.size(), hash) == nullptr) {
        throw std::runtime_error("Erro calculando SHA-256");
    }
    std::string hex;
    for (auto c : hash) {
        hex += std::format("{:02x}", c);
    }
    return hex;
}

export std::string ocr_layout_cache_key(std::string_view tesseract_version,
                                        std::string_view png_sha256) {
    return sha256_hex(std::format("v1:eng:psm-auto:{}:{}", tesseract_version,
                                  png_sha256));
}
}
