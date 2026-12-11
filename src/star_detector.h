#pragma once

#include <opencv2/core.hpp>

#include <vector>

struct StarDetection {
    cv::Point2f pos;
    float flux = 0.f;
};

std::vector<StarDetection> detectStars(const cv::Mat& bgr, int maxStars = 400);
