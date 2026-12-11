#include "fisheye_viewer.h"

#include <opencv2/imgproc.hpp>

#include <QDateTime>
#include <QPainter>

#include <chrono>
#include <cmath>

namespace {

constexpr double kDeg = M_PI / 180.0;
constexpr double kUnixToJd = 2440587.5;

double systemSec() {
    return static_cast<double>(std::chrono::duration_cast<std::chrono::milliseconds>(
                                   std::chrono::system_clock::now().time_since_epoch())
                                   .count()) /
           1000.0;
}

double jdNow() {
    return systemSec() / 86400.0 + kUnixToJd;
}

}

FisheyeViewer::FisheyeViewer(QWidget* parent) : QWidget(parent) {
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setMinimumSize(640, 480);
}

void FisheyeViewer::setFrameSource(FrameSource* source) {
    source_ = source;
}

void FisheyeViewer::setSite(const astro::Site& site) {
    site_ = site;
}

void FisheyeViewer::setCatalog(std::vector<CatalogStar> catalog) {
    catalog_ = std::move(catalog);
}

void FisheyeViewer::setModel(const FisheyeModel& model) {
    model_ = model;
    viewDirty_ = true;
    update();
}

bool FisheyeViewer::calibrateNow(std::string& message) {
    if (!source_) {
        message = "aucune source video";
        return false;
    }
    if (catalog_.empty()) {
        message = "catalogue d'etoiles non charge";
        return false;
    }
    std::vector<StarDetection> detections = detectStars(frame_);
    const double jd = jdNow();
    CalibResult result =
        calibrateWithStars(detections, catalog_, site_, jd, model_, 20.0, frame_.cols, frame_.rows);
    message = std::to_string(result.matched) + " etoiles, rms=" + std::to_string(result.rmsPx) +
              " px" + (result.ok ? "" : " : " + result.error);
    if (result.ok) {
        model_ = result.model;
        viewDirty_ = true;
        lastCalib_ = result;
        hasCalib_ = true;
    }
    update();
    return result.ok;
}

bool FisheyeViewer::saveModel(const std::string& path, std::string& message) {
    if (!model_.save(path)) {
        message = "ecriture impossible : " + path;
        return false;
    }
    message = "calibration sauvegardee : " + path;
    return true;
}

void FisheyeViewer::refreshFrame() {
    if (!source_) return;
    Frame frame;
    if (!source_->read(frame)) return;
    frame_ = frame.bgr;
    viewDirty_ = true;

    const double now = systemSec();
    if (lastFpsTime_ > 0.0) {
        frameCount_++;
        if (now - lastFpsTime_ >= 1.0) {
            fps_ = frameCount_ / (now - lastFpsTime_);
            frameCount_ = 0;
            lastFpsTime_ = now;
        }
    } else {
        lastFpsTime_ = now;
    }
    update();
}

void FisheyeViewer::rebuildViewImage() {
    view_.warp(model_, frame_, viewMat_);
    if (viewMat_.empty()) return;

    if (drawMarks_ && !catalog_.empty()) {
        const double jd = jdNow();
        for (const CatalogStar& s : catalog_) {
            if (s.mag > 5.5) continue;
            const astro::AltAz aa = astro::raDecJ2000ToAltAz(s.raDeg, s.decDeg, jd, site_);
            if (aa.altDeg < 3.0) continue;
            const cv::Point2f p = view_.dirToViewPixel(astro::altAzToDir(aa.altDeg, aa.azDeg));
            if (p.x < 0 || p.y < 0 || p.x >= viewMat_.cols || p.y >= viewMat_.rows) continue;
            cv::drawMarker(viewMat_, p, cv::Scalar(60, 220, 60), cv::MARKER_CROSS, 9, 1);
        }
    }

    cv::cvtColor(viewMat_, viewMat_, cv::COLOR_BGR2RGB);
    viewImage_ = QImage(viewMat_.data, viewMat_.cols, viewMat_.rows, static_cast<int>(viewMat_.step),
                        QImage::Format_RGB888);
    viewDirty_ = false;
}

void FisheyeViewer::paintEvent(QPaintEvent*) {
    if (frame_.empty()) {
        QPainter p(this);
        p.fillRect(rect(), Qt::black);
        p.setPen(Qt::white);
        p.drawText(rect(), Qt::AlignCenter, "en attente d'images...");
        return;
    }
    if (viewDirty_) rebuildViewImage();

    QPainter p(this);
    p.fillRect(rect(), Qt::black);
    if (viewImage_.isNull()) return;

    const double scale =
        std::min(static_cast<double>(width()) / viewImage_.width(),
                 static_cast<double>(height()) / viewImage_.height());
    const int dw = static_cast<int>(viewImage_.width() * scale);
    const int dh = static_cast<int>(viewImage_.height() * scale);
    const int ox = (width() - dw) / 2;
    const int oy = (height() - dh) / 2;
    p.drawImage(QRect(ox, oy, dw, dh), viewImage_);

    p.setPen(QColor(255, 255, 160));
    QFont f = font();
    f.setPointSize(10);
    p.setFont(f);

    QString extra = QString::fromStdString(statusExtra_);
    const QString text = QString("zoom: %1°  |  centre: alt %2° az %3°  |  %4 fps\n"
                                 "%5\n%6")
                             .arg(view_.fovDeg, 5, 'f', 1)
                             .arg(view_.centerAltDeg, 5, 'f', 1)
                             .arg(view_.centerAzDeg, 5, 'f', 1)
                             .arg(fps_, 4, 'f', 1)
                             .arg(QString::fromStdString(model_.describe()))
                             .arg(extra);
    p.drawText(12, 22, text);
    p.drawText(QPoint(12, height() - 12),
               QString("molette: zoom  clic droit: deplacer  C: calibrer  S: sauver  R: reset"));
}

void FisheyeViewer::wheelEvent(QWheelEvent* event) {
    const double factor = event->angleDelta().y() > 0 ? 1.0 / 1.15 : 1.15;
    const double fov = std::clamp(view_.fovDeg * factor, 4.0, 190.0);
    if (fov != view_.fovDeg) {
        view_.fovDeg = fov;
        viewDirty_ = true;
        update();
    }
}

void FisheyeViewer::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::RightButton) {
        panning_ = true;
        panLast_ = event->pos();
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void FisheyeViewer::mouseMoveEvent(QMouseEvent* event) {
    if (!panning_) {
        QWidget::mouseMoveEvent(event);
        return;
    }
    const QPoint d = event->pos() - panLast_;
    panLast_ = event->pos();
    if (d.x() == 0 && d.y() == 0) return;

    cv::Vec3d fwd, right, up;
    view_.viewBasis(fwd, right, up);
    const double k = view_.fovDeg * kDeg / view_.width;
    cv::Vec3d center =
        view_.centerDir() - static_cast<double>(d.x()) * k * right + static_cast<double>(d.y()) * k * up;
    center /= std::max(cv::norm(center), 1e-12);
    astro::dirToAltAz(center, view_.centerAltDeg, view_.centerAzDeg);
    viewDirty_ = true;
    update();
}

void FisheyeViewer::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::RightButton) {
        panning_ = false;
        event->accept();
        return;
    }
    QWidget::mouseReleaseEvent(event);
}

void FisheyeViewer::keyPressEvent(QKeyEvent* event) {
    const int key = event->key();
    if (key == Qt::Key_R) {
        view_.centerAltDeg = 90.0;
        view_.centerAzDeg = 0.0;
        view_.fovDeg = 100.0;
        viewDirty_ = true;
        update();
        return;
    }
    if (key == Qt::Key_C) {
        std::string msg;
        calibrateNow(msg);
        statusExtra_ = "calibration: " + msg;
        update();
        return;
    }
    if (key == Qt::Key_S) {
        std::string msg;
        saveModel("calibration.txt", msg);
        statusExtra_ = msg;
        update();
        return;
    }
    if (key == Qt::Key_M) {
        drawMarks_ = !drawMarks_;
        viewDirty_ = true;
        update();
        return;
    }
    if (key == Qt::Key_Plus && source_) {
        exposureUs_ = std::min(exposureUs_ * 2, 60000000);
        source_->setExposureUs(exposureUs_);
        statusExtra_ = "exposition: " + std::to_string(exposureUs_) + " us";
        update();
        return;
    }
    if (key == Qt::Key_Minus && source_) {
        exposureUs_ = std::max(exposureUs_ / 2, 100);
        source_->setExposureUs(exposureUs_);
        statusExtra_ = "exposition: " + std::to_string(exposureUs_) + " us";
        update();
        return;
    }
    QWidget::keyPressEvent(event);
}
