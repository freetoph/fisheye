#include "asi_source.h"

#ifdef HAVE_ASI

#include "ASICamera2.h"

#include <chrono>
#include <cstring>

namespace {

cv::Mat convertFrame(const unsigned char* data, int width, int height, int format) {
    if (format == ASI_IMG_RGB24) {
        cv::Mat rgb(height, width, CV_8UC3, const_cast<unsigned char*>(data));
        cv::Mat bgr;
        cv::cvtColor(rgb, bgr, cv::COLOR_RGB2BGR);
        return bgr;
    }
    if (format == ASI_IMG_RAW16) {
        cv::Mat raw(height, width, CV_16UC1, const_cast<unsigned char*>(data));
        cv::Mat gray;
        raw.convertTo(gray, CV_8U, 1.0 / 256.0);
        cv::Mat bgr;
        cv::cvtColor(gray, bgr, cv::COLOR_GRAY2BGR);
        return bgr;
    }
    cv::Mat gray(height, width, CV_8UC1, const_cast<unsigned char*>(data));
    cv::Mat bgr;
    cv::cvtColor(gray, bgr, cv::COLOR_GRAY2BGR);
    return bgr;
}

}

AsiSource::AsiSource(int cameraIndex, int exposureUs, int gain)
    : cameraIndex_(cameraIndex), exposureUs_(exposureUs), gain_(gain) {}

AsiSource::~AsiSource() {
    running_ = false;
    if (thread_.joinable()) thread_.join();
}

bool AsiSource::start(std::string& error) {
    const int num = ASIGetNumOfConnectedCameras();
    if (num <= 0) {
        error = "aucune camera ZWO detectee";
        return false;
    }
    if (cameraIndex_ >= num) {
        error = "index camera hors plage (" + std::to_string(num) + " camera(s))";
        return false;
    }

    ASI_CAMERA_INFO info;
    if (ASIGetCameraProperty(&info, cameraIndex_) != ASI_SUCCESS) {
        error = "ASIGetCameraProperty a echoue";
        return false;
    }
    if (ASIOpenCamera(info.CameraID) != ASI_SUCCESS) {
        error = "ASIOpenCamera a echoue";
        return false;
    }
    if (ASIInitCamera(info.CameraID) != ASI_SUCCESS) {
        error = "ASIInitCamera a echoue";
        return false;
    }

    videoFormat_ = ASI_IMG_RAW8;
    for (int i = 0; i < 8; ++i) {
        if (info.SupportedVideoFormat[i] == ASI_IMG_END) break;
        if (info.SupportedVideoFormat[i] == ASI_IMG_RGB24) {
            videoFormat_ = ASI_IMG_RGB24;
            break;
        }
    }

    cameraWidth_ = info.MaxWidth;
    cameraHeight_ = info.MaxHeight;
    if (ASISetROIFormat(info.CameraID, 0, 0, 1, videoFormat_) != ASI_SUCCESS) {
        error = "ASISetROIFormat a echoue";
        return false;
    }

    long exp = exposureUs_.load();
    long gain = gain_.load();
    ASISetControlValue(info.CameraID, ASI_EXPOSURE, exp, ASI_FALSE);
    ASISetControlValue(info.CameraID, ASI_GAIN, gain, ASI_FALSE);
    ASISetControlValue(info.CameraID, ASI_BANDWIDTHOVERLOAD, 40, ASI_FALSE);
    ASISetControlValue(info.CameraID, ASI_FLIP, 0, ASI_FALSE);

    if (ASIStartVideoCapture(info.CameraID) != ASI_SUCCESS) {
        error = "ASIStartVideoCapture a echoue";
        return false;
    }

    info_ = std::string(info.Name) + " " + std::to_string(cameraWidth_) + "x" +
            std::to_string(cameraHeight_);
    running_ = true;
    thread_ = std::thread(&AsiSource::captureLoop, this);
    return true;
}

void AsiSource::captureLoop() {
    const int cameraId = cameraIndex_;
    const size_t bpp = (videoFormat_ == ASI_IMG_RGB24) ? 3 : (videoFormat_ == ASI_IMG_RAW16 ? 2 : 1);
    std::vector<unsigned char> buffer(static_cast<size_t>(cameraWidth_) * cameraHeight_ * bpp);

    while (running_) {
        const long waitUs = std::min<long>(exposureUs_.load() + 200000, 60000000);
        const int rc = ASIGetVideoData(cameraId, buffer.data(),
                                       static_cast<long>(buffer.size()), waitUs / 1000);
        if (rc != ASI_SUCCESS) continue;

        cv::Mat bgr = convertFrame(buffer.data(), cameraWidth_, cameraHeight_, videoFormat_);
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (queue_.size() > 3) queue_.erase(queue_.begin());
            queue_.push_back(bgr);
        }
        long exp = exposureUs_.load();
        ASISetControlValue(cameraId, ASI_EXPOSURE, exp, ASI_FALSE);
    }
    ASIStopVideoCapture(cameraId);
    ASICloseCamera(cameraId);
}

bool AsiSource::read(Frame& frame) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (queue_.empty()) return false;
    frame.bgr = queue_.back();
    queue_.clear();
    frame.simulated = false;
    frame.epochSec = 0.0;
    return true;
}

std::string AsiSource::describe() const {
    return "ZWO " + info_;
}

void AsiSource::setExposureUs(int us) {
    exposureUs_ = us;
}

void AsiSource::setGain(int gain) {
    gain_ = gain;
}

#endif
