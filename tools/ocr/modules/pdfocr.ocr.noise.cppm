export module pdfocr.ocr.noise;

import std;
import opencv4;

namespace pdfocr::ocr::noise {
// BGR como em cv::imread. Dimensões e coordenadas seguem o raster de entrada.
export struct Paper {
    cv::Vec3b color{197, 231, 238};
    float edge = 12, gutter = 30, top = 12, bottom = 1, tilt = 3;
    float clouds = 1.4f, grain = 0.35f;
};

export struct Ink {
    cv::Vec3b color{22, 49, 61};
    float blur = 0.62f, threshold = 0.44f, wear = 0.11f, fading = 0.14f;
};

export struct Profile {
    Paper paper;
    Ink ink;
};

export enum class Side { left, right, none };

export struct Options {
    std::uint32_t seed = 0;
    Side side = Side::left;
    bool line = false;
};

export Profile preset(std::string_view name) {
    if (name == "PO002") {
        return {};
    }
    if (name == "PO009") {
        return {Paper{.color = {216, 250, 253},
                      .edge = 4,
                      .gutter = 23,
                      .clouds = 0.9f},
                Ink{.color = {33, 61, 69}}};
    }
    if (name == "PO023") {
        return {Paper{.color = {177, 211, 220},
                      .edge = 9,
                      .gutter = 17,
                      .top = 7,
                      .bottom = 4,
                      .tilt = -20},
                Ink{.color = {9, 29, 37}, .threshold = 0.49f, .wear = 0.14f}};
    }
    throw std::invalid_argument("perfil desconhecido: " + std::string(name));
}

namespace {
using Histogram = std::array<std::size_t, 256>;

float quantile(const Histogram &hist, double fraction) {
    auto count = std::accumulate(hist.begin(), hist.end(), std::size_t{0});
    const double rank = fraction * (count - 1);
    auto value = [&](std::size_t k) {
        for (int i = 0; i < 256; ++i) {
            if (k < hist[i]) {
                return i;
            }
            k -= hist[i];
        }
        throw std::logic_error("histograma vazio");
    };
    return std::lerp(value(std::floor(rank)), value(std::ceil(rank)),
                     rank - std::floor(rank));
}

cv::Vec3b color_at(const cv::Mat3b &image, int dx, int dy, double fraction) {
    std::array<Histogram, 3> counts{};
    for (int y = dy; y < image.rows - dy; y += 3) {
        const auto *row = image[y];
        for (int x = dx; x < image.cols - dx; x += 3) {
            for (int c = 0; c < 3; ++c) {
                ++counts[c][row[x][c]];
            }
        }
    }
    cv::Vec3b color;
    for (int c = 0; c < 3; ++c) {
        color[c] = static_cast<unsigned char>(quantile(counts[c], fraction));
    }
    return color;
}

cv::Mat1f field(cv::Size size, float scale, cv::RNG &rng) {
    auto cells = [scale](int length) {
        return std::max(2, int(std::round(length / scale)));
    };
    cv::Mat1f grid(cells(size.height), cells(size.width)), result;
    rng.fill(grid, cv::RNG::NORMAL, 0., 1.);
    cv::resize(grid, result, size, 0, 0, cv::INTER_CUBIC);
    return result;
}

unsigned char byte(float v) {
    return static_cast<unsigned char>(
        std::nearbyint(std::clamp(v, 0.f, 255.f)));
}

void check_unit(const cv::Mat1f &mask) {
    if (mask.empty() ||
        !cv::checkRange(mask, true, nullptr, 0., std::nextafter(1.f, 2.f))) {
        throw std::invalid_argument("esperada matriz de cobertura em [0, 1]");
    }
}
} // namespace

export Profile estimate_profile(const cv::Mat3b &image) {
    int h = image.rows, w = image.cols;
    if (std::min(w, h) < 64) {
        throw std::invalid_argument(
            "referência deve ter pelo menos 64 x 64 pixels");
    }
    Profile profile;
    auto &p = profile.paper;
    int dx = std::max(1, w / 100), dy = std::max(1, h / 100);
    p.color = color_at(image, w / 5, h / 5, 0.5);
    profile.ink.color = color_at(image, dx, dy, 0.006);
    const float center = p.color[1];
    if (center - profile.ink.color[1] < 40) {
        throw std::invalid_argument(
            "contraste insuficiente para estimar a tinta");
    }
    auto level = [&](int x0, int x1, int y0, int y1) {
        Histogram hist{};
        for (int y = y0; y < y1; ++y) {
            const auto *row = image[y];
            for (int x = x0; x < x1; ++x) {
                ++hist[row[x][1]];
            }
        }
        return quantile(hist, 0.65);
    };
    float left = level(dx, 2 * dx, h / 4, 3 * h / 4),
          right = level(w - 2 * dx, w - dx, h / 4, 3 * h / 4);
    p.edge = std::max(0.f, center - std::max(left, right)) * 1.25f;
    p.gutter = std::abs(left - right) * 2;
    auto band = [&](int y) { return level(w / 4, 3 * w / 4, y - dy, y + dy); };
    p.tilt = 2 * (band(3 * h / 4) - band(h / 4));
    p.top = 1.3f * std::max(0.f, center - p.tilt / 2 -
                                     level(w / 4, 3 * w / 4, dy, dy + 1));
    p.bottom =
        1.3f * std::max(0.f, center + p.tilt / 2 -
                                 level(w / 4, 3 * w / 4, h - dy, h - dy + 1));
    return profile;
}

export cv::Mat3b render_paper(cv::Size size, Paper p = {}, Options opt = {}) {
    const auto [w, h] = size;
    if (w <= 0 || h <= 0) {
        throw std::invalid_argument("dimensões inválidas");
    }
    for (float v : {p.edge, p.gutter, p.top, p.bottom, p.clouds, p.grain,
                    std::abs(p.tilt)}) {
        if (!(v >= 0 && std::isfinite(v))) {
            throw std::invalid_argument("parâmetro de papel inválido");
        }
    }
    if (opt.line) {
        p.edge = p.gutter = p.top = p.bottom = p.tilt = 0;
    }
    cv::RNG rng(std::uint64_t(opt.seed) + 1);
    auto light = field(size, std::max(w / 10.f, 1.f), rng);
    auto spine = field(cv::Size(1, h), std::max(h / 5.f, 1.f), rng);
    const float width = rng.uniform(0.0176f, 0.0264f);
    std::vector<float> edges(w), shadow(w);
    for (int x = 0; x < w; ++x) {
        float u = float(x) / std::max(1, w - 1);
        edges[x] = p.edge * (std::exp(-u / .058f) + std::exp((u - 1) / .058f));
        if (opt.side != Side::none) {
            shadow[x] = p.gutter *
                        std::exp(-(opt.side == Side::left ? u : 1 - u) / width);
        }
    }
    cv::Mat3b paper(size);
    cv::Mat1f grain(1, w);
    for (int y = 0; y < h; ++y) {
        rng.fill(grain, cv::RNG::NORMAL, 0., p.grain);
        float v = float(y) / std::max(1, h - 1);
        float margin =
            p.top * std::exp(-v / .04f) + p.bottom * std::exp((v - 1) / .04f);
        float gutter = 1 + .08f * spine(y, 0);
        auto *row = paper[y];
        for (int x = 0; x < w; ++x) {
            float l = p.tilt * (v - .5f) + p.clouds * light(y, x) +
                      grain(0, x) - shadow[x] * gutter;
            float b = edges[x] + margin;
            row[x] = cv::Vec3b(byte(p.color[0] + 1.15f * l - 1.85f * b),
                               byte(p.color[1] + l - b),
                               byte(p.color[2] + .83f * l - .18f * b));
        }
    }
    return paper;
}

// Inverte em inteiros para que o branco seja exatamente zero mesmo com FMA.
export cv::Mat1f coverage_from_gray(const cv::Mat1b &gray) {
    if (gray.empty()) {
        throw std::invalid_argument("raster vazio");
    }
    cv::Mat1f mask(gray.size());
    for (int y = 0; y < gray.rows; ++y) {
        for (int x = 0; x < gray.cols; ++x) {
            mask(y, x) = (255 - gray(y, x)) / 255.f;
        }
    }
    return mask;
}

export cv::Mat1f degrade_ink(const cv::Mat1f &coverage, Ink ink = {},
                             std::uint32_t seed = 0) {
    check_unit(coverage);
    if (!(ink.blur >= 0 && ink.blur <= 10 && ink.threshold > 0 &&
          ink.threshold < 1 && ink.wear >= 0 && ink.wear <= 1 &&
          ink.fading >= 0 && ink.fading <= 1)) {
        throw std::invalid_argument("parâmetro de tinta inválido");
    }
    cv::RNG rng(std::uint64_t(seed) + 0x100000001ULL);
    cv::Mat1f alpha;
    if (ink.blur > 0) {
        cv::GaussianBlur(coverage, alpha, cv::Size(), ink.blur);
    } else {
        coverage.copyTo(alpha);
    }
    // Pressão por palavra, desgaste dos traços e variação local de densidade.
    auto pressure = field(alpha.size(), 55, rng);
    auto wear = field(alpha.size(), 2.2f, rng);
    auto fade = field(alpha.size(), 6, rng);
    for (int y = 0; y < alpha.rows; ++y) {
        auto *row = alpha[y];
        for (int x = 0; x < alpha.cols; ++x) {
            float p = pressure(y, x);
            float t = std::clamp(
                ink.threshold + ink.wear * (wear(y, x) + .4f * p), .17f, .83f);
            float density =
                1 - ink.fading * (.55f + .55f * p + .3f * fade(y, x));
            row[x] = std::clamp((row[x] - t) / .34f + .5f, 0.f, 1.f) *
                     std::clamp(density, 0.f, 1.f);
        }
    }
    return alpha;
}

export cv::Mat3b compose(const cv::Mat3b &paper, const cv::Mat1f &alpha,
                         Ink ink = {}) {
    check_unit(alpha);
    if (paper.rows != alpha.rows || paper.cols != alpha.cols) {
        throw std::invalid_argument("dimensões incompatíveis");
    }
    cv::Mat3b result(paper.size());
    for (int y = 0; y < result.rows; ++y) {
        auto *row = result[y];
        for (int x = 0; x < result.cols; ++x) {
            for (int c = 0; c < 3; ++c) {
                float bg = paper(y, x)[c];
                row[x][c] = byte(bg + alpha(y, x) * (ink.color[c] - bg));
            }
        }
    }
    return result;
}

export cv::Mat3b render(const cv::Mat1f &coverage, Profile profile = {},
                        Options opt = {}) {
    auto alpha = degrade_ink(coverage, profile.ink, opt.seed);
    return compose(render_paper(coverage.size(), profile.paper, opt), alpha,
                   profile.ink);
}
} // namespace pdfocr::ocr::noise
