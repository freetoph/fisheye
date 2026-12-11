#pragma once

#include "frame_source.h"

#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#ifdef HAVE_ASI

class AsiSource : public FrameSource {
public:
    AsiSource(int cameraIndex, int exposureUs, int gain);
    ~AsiSource() override;

    bool start(std::string& error);
    bool read(Frame& frame) override;
    std::string describe() const override;
    void setExposureUs(int us) override;
    void setGain(int gain) override;

private:
    void captureLoop();

    int cameraIndex_;
    std::atomic<long> exposureUs_;
    std::atomic<long> gain_;
    std::atomic<bool> running_{false};
    std::thread thread_;
    std::mutex mutex_;
    std::vector<cv::Mat> queue_;
    int cameraWidth_ = 0;
    int cameraHeight_ = 0;
    int videoFormat_ = 0;
    std::string info_;
};

#endif
