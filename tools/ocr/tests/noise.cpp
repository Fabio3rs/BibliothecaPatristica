#!/usr/bin/env -S cxx_execute

import std;
import opencv4;
import pdfocr.ocr.noise;

namespace n = pdfocr::ocr::noise;

void check(bool ok) {
    if (!ok) {
        throw std::runtime_error("falha na regressão de ruído");
    }
}

template <class F> void rejects(F fn) {
    try {
        fn();
    } catch (const std::invalid_argument &) {
        return;
    }
    throw std::runtime_error("entrada inválida aceita");
}

bool same(const cv::Mat3b &a, const cv::Mat3b &b) {
    return a.rows == b.rows && a.cols == b.cols && a.isContinuous() &&
           b.isContinuous() &&
           std::memcmp(a.data, b.data, a.total() * a.elemSize()) == 0;
}

int main() {
    cv::Mat1b ramp(1, 256);
    for (int x = 0; x < 256; ++x) {
        ramp(0, x) = static_cast<unsigned char>(x);
    }
    auto converted = n::coverage_from_gray(ramp);
    check(converted(0, 0) == 1 && converted(0, 255) == 0);
    for (int x = 1; x < 256; ++x) {
        check(converted(0, x) < converted(0, x - 1));
    }
    check(n::render(converted).cols == 256);
    cv::Mat1f mask(96, 160, 0.f);
    for (int y = 25; y < 50; ++y) {
        for (int x = 45; x < 120; ++x) {
            mask(y, x) = 1;
        }
    }
    auto profile = n::preset("PO009");
    n::Options opt{.seed = 11};
    auto paper = n::render_paper(mask.size(), profile.paper, opt);
    auto alpha = n::degrade_ink(mask, profile.ink, opt.seed);
    auto result = n::render(mask, profile, opt);
    auto layers = n::compose(paper, alpha, profile.ink);
    check(same(result, layers));
    check(!same(result, n::render(mask, profile, {.seed = 12})));
    check(mask(40, 70) == 1 && result(40, 70)[1] < 150 &&
          result(0, 0)[0] == paper(0, 0)[0]);
    auto flat = profile.paper;
    flat.grain = flat.clouds = 0;
    auto left = n::render_paper(mask.size(), flat);
    auto right = n::render_paper(mask.size(), flat, {.side = n::Side::right});
    check(left(40, 0)[1] < right(40, 0)[1] &&
          left(40, 0)[1] == right(40, 159)[1]);
    auto strip = n::render_paper(mask.size(), flat, {.line = true});
    check(strip(0, 0)[1] == 250 && strip(95, 159)[0] == 216);
    auto ref = n::compose(strip, mask, profile.ink);
    auto estimated = n::estimate_profile(ref);
    check(estimated.paper.color[0] == 216 && estimated.ink.color[1] == 61);
    rejects([&] { n::estimate_profile(strip); });
    rejects([&] { n::compose(strip, cv::Mat1f(2, 2, 0.f)); });
    mask(0, 0) = std::numeric_limits<float>::quiet_NaN();
    rejects([&] { n::render(mask); });
    std::println("noise: ok");
}
