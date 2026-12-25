#!/usr/bin/env -S cxx_execute

import std;
import opencv4;

int main() {
    cv::Mat1f image(100, 100, 0.5f);
    cv::Mat blurred;

    cv::GaussianBlur(image, blurred, cv::Size(5, 5), 1.0);

    std::println("Média: {}", cv::mean(blurred)[0]);
}

