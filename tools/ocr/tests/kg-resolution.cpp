#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import nlohmann_json;
import pdfocr.ocr.kg_resolution;

namespace {
using J = nlohmann::json;
using S = std::string;
void check(bool condition, const S &name) {
    if (!condition) {
        throw std::runtime_error(name);
    }
}
} // namespace

int main() try {
    using namespace pdfocr::ocr::kg::resolution;
    const S a = "PL010:p1:b1@263", b = "PL010:p1:b3@0", c = "PL010:p1:b4@0";
    auto block = [](S id, S text, S section = "s1") -> J {
        return {{"id", id}, {"section", section}, {"text", text}};
    };
    auto blocks = J::array({block(a, "α. secundum quod\n  "),
                            block(b, "\n   scriptum est in Evangelio")});
    const S q = "secundum quod\n    scriptum est";
    auto seam = recover(blocks, b, q);
    check(seam.at("method") == "cross_block" &&
              seam.at("segments").size() == 2 &&
              seam.at("segments")[0].at("text") == "secundum quod" &&
              seam.at("segments")[1].at("text") == "scriptum est",
          "seam");
    check(recover(blocks, a, q) == seam, "either side");
    check(recover(blocks, b, "secundum quod").at("method") ==
              "locator_recovered",
          "relocation");
    check(recover(blocks, c, "secundum quod").is_null(), "unknown locator");
    auto other = blocks;
    other[1]["section"] = "s2";
    check(recover(other, b, q).is_null() &&
              recover(other, b, "secundum quod").is_null(),
          "section");
    other = blocks;
    other[1]["id"] = "PL010:p2:b1@0";
    check(recover(other, a, q).is_null(), "page");
    other = blocks;
    other.push_back(block(c, "secundum quod"));
    check(recover(other, b, "secundum quod").is_null(), "duplicate block");
    other = blocks;
    other[0]["text"] = "secundum quod et secundum quod";
    check(recover(other, b, "secundum quod").is_null() &&
              recover(other, b, q).is_null(),
          "duplicate occurrence");
    other = blocks;
    other[0]["text"] = "secundum quod non";
    check(recover(other, b, q).is_null(), "omitted negation");
    other = J::array({blocks[0], block(c, "non"), blocks[1]});
    check(recover(other, b, q).is_null(), "skipped span");

    const S note = "(Vid. lib. in Constant. n. 20)", lhs = "α Imago Dei",
            rhs = ": sed et hominem";
    auto gap = [&](const S &middle) {
        return recover(J::array({block(a, lhs + " " + middle + " " + rhs)}), a,
                       lhs + " " + rhs);
    };
    auto hit = gap(note);
    check(hit.at("method") == "editorial_gap" &&
              hit.at("omitted").at("text") == note &&
              hit.at("omitted").at("start_byte") == 263 + lhs.size() + 1 &&
              hit.at("segments")[1].at("text") == rhs,
          "editorial bytes");
    check(gap("(non)").is_null() && gap("non").is_null() &&
              gap(note + " " + note).is_null(),
          "arbitrary gap");
    J one = {{"path", "p"},
             {"term", "rex"},
             {"surface", "regis"},
             {"locator", "L"},
             {"start_byte", 15},
             {"end_byte", 20},
             {"shared_lexemes", J::array({1})}};
    auto match = [&](J candidates) {
        return morphology({{"candidates", candidates}}, "p", "rex", "L", 10,
                          "vere regis");
    };
    check(match(J::array({one})) == one, "morphology");
    check(match(J::array({one, one})).is_null(), "multiple positions");
    one["shared_lexemes"].push_back(2);
    check(match(J::array({one})).is_null(), "multiple lexemes");
    one["shared_lexemes"] = J::array({1});
    one["start_byte"] = 14;
    check(match(J::array({one})).is_null(), "incorrect offset");
    std::println("kg-resolution OK");
} catch (const std::exception &e) {
    std::println(stderr, "kg-resolution test: {}", e.what());
    return 1;
}
