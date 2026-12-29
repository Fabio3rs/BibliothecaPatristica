export module pdfocr.ocr.retry_policy;

import std;
import openai;

namespace pdfocr::ocr::retry {
using Json = openai::Json;

// Nested thresholds for suggestions already screened by retry::suggest.
export std::string policies(const Json &g) {
    if (g.at("source") != "icu" ||
        g.value("reason", "") == "line_assignment" || !g.contains("candidate")) {
        return {};
    }
    const auto &a = g.at("original"), &b = g.at("candidate");
    if (a.at("script") == g.at("expected_script") || b.at("script") != g.at("expected_script") ||
        b.at("script_letters").get<int>() * 10 < 9 * b.at("letters").get<int>() || g.at("gain") < 15 ||
        b.at("confidence") < 50 || b.at("support") <= a.at("support")) {
        return {};
    }
    if (g.at("coverage") < 0.8 || 4 * b.at("letters").get<int>() < 3 * a.at("letters").get<int>()) {
        return "A";
    }
    if (b.at("confidence") < 60 || b.at("support") < 0.2) {
        return "AB";
    }
    return b.at("confidence") >= 65 && b.at("support") >= 0.3 ? "ABCD" : "ABC";
}
}
