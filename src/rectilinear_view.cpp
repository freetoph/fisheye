#include "rectilinear_view.h"

#include <opencv2/imgproc.hpp>

#include <cmath>

namespace {

constexpr double kDeg = M_PI / 180.0;

}

cv::Vec3d RectilinearView::centerDir() const {
    const double a = centerAltDeg * kDeg;
    const double z = centerAzDeg * kDeg;
    return {std::cos(a) * std::sin(z), std::cos(a) * std::cos(z), std::sin(a)};
}

void RectilinearView::viewBasis(cv::Vec3d& fwd, cv::Vec3d& right, cv::Vec3d& up) const {
    fwd = centerDir();
    const double az = centerAzDeg * kDeg;
    right = cv::Vec3d(std::cos(az), -std::sin(az), 0.0);
    up = right.cross(fwd);
}

cv::Point2f RectilinearView::dirToViewPixel(const cv::Vec3d& dir) const {
    cv::Vec3d fwd, right, up;
    viewBasis(fwd, right, up);
    const double p = dir.dot(fwd);
    if (p <= 1e-6) return {-1.f, -1.f};
    const double tanH = std::tan(fovDeg * kDeg / 2.0);
    const double x = (dir.dot(right) / p) / tanH;
    const double y = (dir.dot(up) / p) / (tanH * static_cast<double>(height) / width);
    return {static_cast<float>((x + 1.0) * 0.5 * width),
            static_cast<float>((1.0 - y) * 0.5 * height)};
}

void RectilinearView::buildMaps(const FisheyeModel& model, cv::Mat& mapx, cv::Mat& mapy) const {
    cv::Vec3d fwd, right, up;
    viewBasis(fwd, right, up);
    const double tanH = std::tan(fovDeg * kDeg / 2.0);
    const double tanV = tanH * static_cast<double>(height) / width;

    mapx.create(height, width, CV_32FC1);
    mapy.create(height, width, CV_32FC1);

#pragma omp parallel for schedule(static)
    for (int j = 0; j < height; ++j) {
        auto* mx = mapx.ptr<float>(j);
        auto* my = mapy.ptr<float>(j);
        for (int i = 0; i < width; ++i) {
            const double u = (2.0 * (i + 0.5) / width - 1.0) * tanH;
            const double v = (1.0 - 2.0 * (j + 0.5) / height) * tanV;
            cv::Vec3d d = fwd + u * right + v * up;
            d /= std::max(cv::norm(d), 1e-12);
            const cv::Point2f p = model.project(d);
            mx[i] = p.x;
            my[i] = p.y;
        }
    }
}

void RectilinearView::warp(const FisheyeModel& model, const cv::Mat& frame, cv::Mat& out) const {
    cv::Mat mapx, mapy;
    buildMaps(model, mapx, mapy);
    cv::remap(frame, out, mapx, mapy, cv::INTER_LINEAR, cv::BORDER_CONSTANT, cv::Scalar(0, 0, 0));
}
