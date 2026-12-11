#pragma once

#include "astro.h"
#include "frame_source.h"
#include "fisheye_model.h"
#include "star_catalog.h"

#include <atomic>
#include <string>

class SimSource : public FrameSource {
public:
    SimSource(int width, int height, FisheyeModel model, std::vector<CatalogStar> catalog,
              astro::Site site, double timeAccel, unsigned seed = 7);

    bool read(Frame& frame) override;
    std::string describe() const override;

private:
    int width_;
    int height_;
    FisheyeModel model_;
    std::vector<CatalogStar> catalog_;
    double timeAccel_;
    double startEpoch_;
    astro::Site site_;
    std::atomic<double> exposureUs_{1000000.0};
    std::atomic<int> gain_{100};
};
