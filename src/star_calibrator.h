#pragma once

#include <opencv2/core.hpp>

#include "astro.h"
#include "fisheye_model.h"
#include "star_catalog.h"
#include "star_detector.h"

#include <string>
#include <vector>

struct CalibResult {
    bool ok = false;
    FisheyeModel model;
    double rmsPx = 0.0;
    int matched = 0;
    std::string error;
};

CalibResult calibrateWithStars(const std::vector<StarDetection>& detections,
                               const std::vector<CatalogStar>& catalog, const astro::Site& site,
                               double jd, const FisheyeModel& initial, double tolPx = 60.0,
                               int imageWidth = 0, int imageHeight = 0);
