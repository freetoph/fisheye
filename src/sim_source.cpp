#include "sim_source.h"

#include "astro.h"

#include <opencv2/imgproc.hpp>

#include <chrono>
#include <cmath>
#include <ctime>

namespace {

double systemEpochSec() {
    return static_cast<double>(std::chrono::duration_cast<std::chrono::milliseconds>(
                                   std::chrono::system_clock::now().time_since_epoch())
                                   .count()) /
           1000.0;
}

void drawStar(cv::Mat& img, cv::Point2f p, float sigma, float peak) {
    const int r = std::max(2, static_cast<int>(std::ceil(sigma * 3.0f)));
    const int x0 = std::max(0, static_cast<int>(p.x) - r);
    const int x1 = std::min(img.cols - 1, static_cast<int>(p.x) + r);
    const int y0 = std::max(0, static_cast<int>(p.y) - r);
    const int y1 = std::min(img.rows - 1, static_cast<int>(p.y) + r);
    for (int y = y0; y <= y1; ++y) {
        auto* row = img.ptr<float>(y);
        for (int x = x0; x <= x1; ++x) {
            const float dx = x - p.x;
            const float dy = y - p.y;
            const float v = peak * std::exp(-(dx * dx + dy * dy) / (2.0f * sigma * sigma));
            row[x] = std::min(1.0f, row[x] + v);
        }
    }
}

}

SimSource::SimSource(int width, int height, FisheyeModel model, std::vector<CatalogStar> catalog,
                     astro::Site site, double timeAccel, unsigned seed)
    : width_(width), height_(height), model_(std::move(model)),
      catalog_(std::move(catalog)), site_(site), timeAccel_(timeAccel),
      startEpoch_(systemEpochSec()) {
    cv::theRNG().state = seed;
}

std::string SimSource::describe() const {
    return "simulation (" + std::to_string(catalog_.size()) + " etoiles, x" +
           std::to_string(timeAccel_) + " temps)";
}

bool SimSource::read(Frame& frame) {
    const double elapsed = (systemEpochSec() - startEpoch_) * timeAccel_;

    std::tm utc{};
    const time_t tt = static_cast<time_t>(systemEpochSec());
    gmtime_r(&tt, &utc);
    double jd = astro::julianDayUTC(utc.tm_year + 1900, utc.tm_mon + 1, utc.tm_mday, utc.tm_hour,
                                    utc.tm_min, utc.tm_sec + utc.tm_isdst * 0.0);
    jd += elapsed / 86400.0;

    cv::Mat img(height_, width_, CV_32FC1, cv::Scalar(0.f));

    for (const CatalogStar& s : catalog_) {
        if (s.mag > 6.5) continue;
        const astro::AltAz aa = astro::raDecJ2000ToAltAz(s.raDeg, s.decDeg, jd, site_);
        if (aa.altDeg < 2.0) continue;
        const cv::Point2f p = model_.project(astro::altAzToDir(aa.altDeg, aa.azDeg));
        if (p.x < -10 || p.y < -10 || p.x > width_ + 10 || p.y > height_ + 10) continue;
        const float peak = std::pow(10.0f, -0.4f * static_cast<float>(s.mag)) * 8.0f;
        const float sigma = 1.1f + 0.25f * static_cast<float>(gain_ / 100);
        drawStar(img, p, sigma, std::min(peak, 4.0f));
    }

    cv::Mat noise(height_, width_, CV_32FC1);
    cv::randn(noise, 0.004, 0.002);
    img += noise;

    img.convertTo(img, CV_8U, 255.0);

    cv::Mat bgr;
    cv::cvtColor(img, bgr, cv::COLOR_GRAY2BGR);
    frame.bgr = bgr;
    frame.simulated = true;
    frame.epochSec = jd;
    return true;
}
