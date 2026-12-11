#include "astro.h"
#include "fisheye_model.h"
#include "rectilinear_view.h"
#include "star_calibrator.h"
#include "star_catalog.h"
#include "star_detector.h"

#include <opencv2/imgproc.hpp>

#include <cmath>
#include <cstdio>

int main() {
    FisheyeModel truth;
    truth.cx = 960.0;
    truth.cy = 540.0;
    truth.f = 450.0;
    truth.k1 = 0.02;
    truth.k2 = -0.005;
    truth.rotDeg = 5.0;
    truth.axisAltDeg = 89.6;
    truth.axisAzDeg = 12.0;

    astro::Site site{48.8566, 2.3522};
    const double jd = astro::julianDayUTC(2025, 6, 1, 22, 0, 0.0);

    std::vector<CatalogStar> catalog = loadCatalog("data/stars_bright.csv");
    if (catalog.size() < 20) {
        std::printf("ECHEC: catalogue trop petit (%zu)\n", catalog.size());
        return 1;
    }

    const int w = 1920, h = 1080;
    cv::Mat img(h, w, CV_32FC1, cv::Scalar(0.f));
    int drawn = 0;
    for (const CatalogStar& s : catalog) {
        const astro::AltAz aa = astro::raDecJ2000ToAltAz(s.raDeg, s.decDeg, jd, site);
        if (aa.altDeg < 3.0) continue;
        const cv::Point2f p = truth.project(astro::altAzToDir(aa.altDeg, aa.azDeg));
        if (p.x < 5 || p.y < 5 || p.x > w - 5 || p.y > h - 5) continue;
        const float peak = std::pow(10.0f, -0.4f * static_cast<float>(s.mag)) * 3.0f;
        for (int y = -4; y <= 4; ++y) {
            for (int x = -4; x <= 4; ++x) {
                const int px = static_cast<int>(p.x) + x;
                const int py = static_cast<int>(p.y) + y;
                if (px < 0 || py < 0 || px >= w || py >= h) continue;
                const float v = peak * std::exp(-static_cast<float>(x * x + y * y) / 2.5f);
                img.at<float>(py, px) = std::min(1.0f, img.at<float>(py, px) + v);
            }
        }
        ++drawn;
    }
    cv::Mat noise(h, w, CV_32FC1);
    cv::randn(noise, 0.004, 0.002);
    img += noise;
    cv::Mat frame;
    img.convertTo(frame, CV_8U, 255.0);
    cv::Mat bgr;
    cv::cvtColor(frame, bgr, cv::COLOR_GRAY2BGR);

    std::vector<StarDetection> detections = detectStars(bgr);
    std::printf("etoiles dessinees: %d, detectees: %zu\n", drawn, detections.size());
    if (detections.size() < 15) {
        std::printf("ECHEC: detection insuffisante\n");
        return 1;
    }

    FisheyeModel initial = truth;
    initial.cx += 8.0;
    initial.cy -= 6.0;
    initial.f *= 0.97;
    initial.k1 = 0.0;
    initial.k2 = 0.0;
    initial.rotDeg = 0.0;
    initial.axisAltDeg = 90.0;
    initial.axisAzDeg = 0.0;

    CalibResult result = calibrateWithStars(detections, catalog, site, jd, initial, 260.0, w, h);
    if (!result.ok) {
        std::printf("ECHEC calibration: %s\n", result.error.c_str());
        return 1;
    }

    std::printf("calibration: rms=%.3f px, %d etoiles\n", result.rmsPx, result.matched);
    std::printf("modele: %s\n", result.model.describe().c_str());

    const bool ok = result.rmsPx < 2.0 &&
                    std::abs(result.model.f - truth.f) / truth.f < 0.02 &&
                    std::abs(result.model.cx - truth.cx) < 4.0 &&
                    std::abs(result.model.cy - truth.cy) < 4.0 &&
                    std::abs(result.model.axisAltDeg - truth.axisAltDeg) < 1.0 &&
                    std::abs(result.model.k1 - truth.k1) < 0.01;
    std::printf("%s\n", ok ? "OK" : "ECHEC: parametres trop eloignes de la verite");
    return ok ? 0 : 1;
}
