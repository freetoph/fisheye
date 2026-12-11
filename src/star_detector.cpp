#include "star_detector.h"

#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <cmath>

std::vector<StarDetection> detectStars(const cv::Mat& bgr, int maxStars) {
    cv::Mat gray;
    if (bgr.channels() == 3)
        cv::cvtColor(bgr, gray, cv::COLOR_BGR2GRAY);
    else
        gray = bgr;
    gray.convertTo(gray, CV_32F);

    cv::Mat blurred;
    cv::GaussianBlur(gray, blurred, cv::Size(3, 3), 0.8);

    cv::Scalar mean, stddev;
    cv::meanStdDev(blurred, mean, stddev);
    const double threshold = std::max(2.0, mean[0] + 4.0 * stddev[0]);

    cv::Mat bin;
    cv::threshold(blurred, bin, threshold, 1.0, cv::THRESH_BINARY);
    bin.convertTo(bin, CV_8U);

    cv::Mat labels, stats, centroids;
    const int n = cv::connectedComponentsWithStats(bin, labels, stats, centroids, 8, CV_32S);

    std::vector<StarDetection> stars;
    stars.reserve(static_cast<size_t>(n));
    for (int i = 1; i < n; ++i) {
        const int area = stats.at<int>(i, cv::CC_STAT_AREA);
        if (area < 2 || area > 400) continue;
        const int x0 = stats.at<int>(i, cv::CC_STAT_LEFT);
        const int y0 = stats.at<int>(i, cv::CC_STAT_TOP);
        const int w = stats.at<int>(i, cv::CC_STAT_WIDTH);
        const int h = stats.at<int>(i, cv::CC_STAT_HEIGHT);
        if (w > 40 || h > 40) continue;

        double sx = 0.0, sy = 0.0, sw = 0.0;
        for (int y = y0; y < y0 + h; ++y) {
            const int* lr = labels.ptr<int>(y);
            const float* gr = blurred.ptr<float>(y);
            for (int x = x0; x < x0 + w; ++x) {
                if (static_cast<int>(lr[x]) != i) continue;
                const float v = gr[x] - static_cast<float>(threshold);
                if (v <= 0.f) continue;
                sx += v * x;
                sy += v * y;
                sw += v;
            }
        }
        if (sw <= 0.0) continue;

        const float cxp = static_cast<float>(sx / sw);
        const float cyp = static_cast<float>(sy / sw);
        const float nx = cxp / static_cast<float>(bin.cols);
        const float ny = cyp / static_cast<float>(bin.rows);
        const float r2 = (nx - 0.5f) * (nx - 0.5f) + (ny - 0.5f) * (ny - 0.5f);
        if (r2 > 0.25f) continue;

        StarDetection d;
        d.pos = {cxp, cyp};
        d.flux = static_cast<float>(sw);
        stars.push_back(d);
    }

    std::sort(stars.begin(), stars.end(),
              [](const StarDetection& a, const StarDetection& b) { return a.flux > b.flux; });
    if (static_cast<int>(stars.size()) > maxStars) stars.resize(maxStars);
    return stars;
}
