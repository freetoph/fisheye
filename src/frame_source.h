#pragma once

#include <opencv2/core.hpp>

#include <string>

struct Frame {
    cv::Mat bgr;
    double epochSec = 0.0;
    bool simulated = false;
};

class FrameSource {
public:
    virtual ~FrameSource() = default;
    virtual bool read(Frame& frame) = 0;
    virtual std::string describe() const = 0;
    virtual void setExposureUs(int) {}
    virtual void setGain(int) {}
};
