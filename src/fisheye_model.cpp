#include "fisheye_model.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>

namespace {

double wrapDeg(double d) {
    double x = std::fmod(d, 360.0);
    return x < 0.0 ? x + 360.0 : x;
}

}

cv::Vec3d FisheyeModel::axis() const {
    const double a = axisAltDeg * (M_PI / 180.0);
    const double z = axisAzDeg * (M_PI / 180.0);
    return {std::cos(a) * std::sin(z), std::cos(a) * std::cos(z), std::sin(a)};
}

void FisheyeModel::cameraBasis(cv::Vec3d& xc, cv::Vec3d& yc) const {
    const cv::Vec3d a = axis();
    const double az = axisAzDeg * (M_PI / 180.0);
    xc = cv::Vec3d(std::cos(az), -std::sin(az), 0.0);
    yc = a.cross(xc);
}

double FisheyeModel::radius(double theta) const {
    return f * (theta + k1 * theta * theta * theta + k2 * theta * theta * theta * theta * theta);
}

double FisheyeModel::thetaFromRadius(double r) const {
    double theta = r / std::max(f, 1e-9);
    for (int i = 0; i < 8; ++i) {
        const double t2 = theta * theta;
        const double h = theta + k1 * theta * t2 + k2 * theta * t2 * t2 - r / std::max(f, 1e-9);
        const double dh = 1.0 + 3.0 * k1 * t2 + 5.0 * k2 * t2 * t2;
        if (std::abs(dh) < 1e-12) break;
        theta -= h / dh;
        if (theta < 0.0) theta = 0.0;
    }
    return theta;
}

cv::Point2f FisheyeModel::project(const cv::Vec3d& dir) const {
    const cv::Vec3d a = axis();
    cv::Vec3d xc, yc;
    cameraBasis(xc, yc);
    const double dot = std::clamp(dir.dot(a), -1.0, 1.0);
    const double theta = std::acos(dot);
    const double psi = std::atan2(dir.dot(yc), dir.dot(xc));
    const double r = radius(theta);
    const double rot = rotDeg * (M_PI / 180.0);
    return {static_cast<float>(cx + r * std::cos(psi + rot)),
            static_cast<float>(cy + r * std::sin(psi + rot))};
}

cv::Vec3d FisheyeModel::unproject(const cv::Point2f& px) const {
    const cv::Vec3d a = axis();
    cv::Vec3d xc, yc;
    cameraBasis(xc, yc);
    const double dx = px.x - cx;
    const double dy = px.y - cy;
    const double r = std::sqrt(dx * dx + dy * dy);
    const double theta = thetaFromRadius(r);
    const double rot = rotDeg * (M_PI / 180.0);
    const double psi = std::atan2(dy, dx) - rot;
    const cv::Vec3d dir = std::cos(theta) * a +
                          std::sin(theta) * (std::cos(psi) * xc + std::sin(psi) * yc);
    return dir / std::max(cv::norm(dir), 1e-12);
}

bool FisheyeModel::save(const std::string& path) const {
    std::ofstream out(path);
    if (!out) return false;
    char buf[512];
    auto line = [&](const char* key, double v) {
        std::snprintf(buf, sizeof(buf), "%s %.10f\n", key, v);
        out << buf;
    };
    line("cx", cx);
    line("cy", cy);
    line("f", f);
    line("k1", k1);
    line("k2", k2);
    line("rotDeg", rotDeg);
    line("axisAltDeg", axisAltDeg);
    line("axisAzDeg", axisAzDeg);
    return static_cast<bool>(out);
}

bool FisheyeModel::load(const std::string& path) {
    std::ifstream in(path);
    if (!in) return false;
    std::string key;
    double v = 0.0;
    while (in >> key >> v) {
        if (key == "cx") cx = v;
        else if (key == "cy") cy = v;
        else if (key == "f") f = v;
        else if (key == "k1") k1 = v;
        else if (key == "k2") k2 = v;
        else if (key == "rotDeg") rotDeg = v;
        else if (key == "axisAltDeg") axisAltDeg = v;
        else if (key == "axisAzDeg") axisAzDeg = v;
    }
    return true;
}

std::string FisheyeModel::describe() const {
    char buf[256];
    std::snprintf(buf, sizeof(buf),
                  "c=(%.1f,%.1f) f=%.1fpx/rad k=(%.3f,%.3f) rot=%.1fdeg axe=(%.1f,%.1f)", cx, cy,
                  f, k1, k2, rotDeg, axisAltDeg, axisAzDeg);
    return buf;
}
