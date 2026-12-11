#pragma once

#include "frame_source.h"
#include "fisheye_model.h"
#include "rectilinear_view.h"
#include "star_calibrator.h"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QWheelEvent>
#include <QWidget>

#include <atomic>
#include <string>

class FisheyeViewer : public QWidget {
public:
    FisheyeViewer(QWidget* parent = nullptr);

    void setFrameSource(FrameSource* source);
    void setSite(const astro::Site& site);
    void setCatalog(std::vector<CatalogStar> catalog);
    void setModel(const FisheyeModel& model);
    const FisheyeModel& model() const { return model_; }

    bool calibrateNow(std::string& message);
    bool saveModel(const std::string& path, std::string& message);
    void tick() { refreshFrame(); }

protected:
    void paintEvent(QPaintEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    void refreshFrame();
    void rebuildViewImage();

    FrameSource* source_ = nullptr;
    astro::Site site_;
    std::vector<CatalogStar> catalog_;
    FisheyeModel model_;
    RectilinearView view_;

    cv::Mat frame_;
    cv::Mat viewMat_;
    QImage viewImage_;
    bool viewDirty_ = true;
    bool drawMarks_ = true;

    bool panning_ = false;
    QPoint panLast_;

    CalibResult lastCalib_;
    bool hasCalib_ = false;

    std::string statusExtra_;
    int exposureUs_ = 1000000;
    int frameCount_ = 0;
    double lastFpsTime_ = 0.0;
    double fps_ = 0.0;
};
