#pragma once

#include <opencv2/core.hpp>

#include <string>
#include <vector>

struct FisheyeModel {
    double cx = 960.0;
    double cy = 540.0;
    double f = 450.0;
    double k1 = 0.0;
    double k2 = 0.0;
    double rotDeg = 0.0;
    double axisAltDeg = 90.0;
    double axisAzDeg = 0.0;

    cv::Vec3d axis() const;
    void cameraBasis(cv::Vec3d& xc, cv::Vec3d& yc) const;
    double radius(double theta) const;
    double thetaFromRadius(double r) const;

    cv::Point2f project(const cv::Vec3d& dir) const;
    cv::Vec3d unproject(const cv::Point2f& px) const;

    bool save(const std::string& path) const;
    bool load(const std::string& path);
    std::string describe() const;
};
