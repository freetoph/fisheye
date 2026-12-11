#pragma once

#include <opencv2/core.hpp>

#include "fisheye_model.h"

struct RectilinearView {
    double centerAltDeg = 90.0;
    double centerAzDeg = 0.0;
    double fovDeg = 100.0;
    int width = 1280;
    int height = 720;

    cv::Vec3d centerDir() const;
    void viewBasis(cv::Vec3d& fwd, cv::Vec3d& right, cv::Vec3d& up) const;
    cv::Point2f dirToViewPixel(const cv::Vec3d& dir) const;

    void buildMaps(const FisheyeModel& model, cv::Mat& mapx, cv::Mat& mapy) const;
    void warp(const FisheyeModel& model, const cv::Mat& frame, cv::Mat& out) const;
};
