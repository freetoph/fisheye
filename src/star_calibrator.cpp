#include "star_calibrator.h"

#include <opencv2/core.hpp>

#include <algorithm>
#include <cmath>

namespace {

constexpr int kNumParams = 8;

std::vector<double> modelToParams(const FisheyeModel& m) {
    return {m.cx, m.cy, m.f, m.k1, m.k2, m.axisAltDeg, m.axisAzDeg, m.rotDeg};
}

FisheyeModel paramsToModel(const double* p, const FisheyeModel& base) {
    FisheyeModel m = base;
    m.cx = p[0];
    m.cy = p[1];
    m.f = std::max(p[2], 10.0);
    m.k1 = p[3];
    m.k2 = p[4];
    m.axisAltDeg = std::clamp(p[5], 0.0, 180.0);
    m.axisAzDeg = p[6];
    m.rotDeg = p[7];
    return m;
}

struct Pair {
    cv::Point2f image;
    cv::Vec3d dir;
};

std::vector<Pair> predict(const FisheyeModel& model, const std::vector<CatalogStar>& catalog,
                          const astro::Site& site, double jd, int imgW, int imgH) {
    std::vector<Pair> pairs;
    for (const CatalogStar& s : catalog) {
        if (s.mag > 6.0) continue;
        const astro::AltAz aa = astro::raDecJ2000ToAltAz(s.raDeg, s.decDeg, jd, site);
        if (aa.altDeg < 5.0) continue;
        const cv::Vec3d dir = astro::altAzToDir(aa.altDeg, aa.azDeg);
        const cv::Point2f p = model.project(dir);
        if (p.x < -30 || p.y < -30 || p.x > imgW + 30 || p.y > imgH + 30) continue;
        pairs.push_back({p, dir});
    }
    return pairs;
}

std::vector<Pair> match(const std::vector<Pair>& predicted,
                        const std::vector<StarDetection>& detections, double tolPx) {
    struct Cand {
        int pred;
        int det;
        double d2;
    };
    std::vector<Cand> cands;
    for (int i = 0; i < static_cast<int>(predicted.size()); ++i) {
        for (int j = 0; j < static_cast<int>(detections.size()); ++j) {
            const double dx = predicted[i].image.x - detections[j].pos.x;
            const double dy = predicted[i].image.y - detections[j].pos.y;
            const double d2 = dx * dx + dy * dy;
            if (d2 < tolPx * tolPx) cands.push_back({i, j, d2});
        }
    }
    std::sort(cands.begin(), cands.end(),
              [](const Cand& a, const Cand& b) { return a.d2 < b.d2; });

    std::vector<bool> usedPred(predicted.size(), false);
    std::vector<bool> usedDet(detections.size(), false);
    std::vector<Pair> pairs;
    for (const Cand& c : cands) {
        if (usedPred[c.pred] || usedDet[c.det]) continue;
        usedPred[c.pred] = true;
        usedDet[c.det] = true;
        pairs.push_back({detections[c.det].pos, predicted[c.pred].dir});
    }
    return pairs;
}

double computeResiduals(const std::vector<Pair>& pairs, const double* p,
                        const FisheyeModel& base, std::vector<double>& residuals) {
    const FisheyeModel m = paramsToModel(p, base);
    residuals.resize(pairs.size() * 2);
    double sum2 = 0.0;
    for (size_t i = 0; i < pairs.size(); ++i) {
        const cv::Point2f pr = m.project(pairs[i].dir);
        residuals[2 * i] = pr.x - pairs[i].image.x;
        residuals[2 * i + 1] = pr.y - pairs[i].image.y;
        sum2 += residuals[2 * i] * residuals[2 * i] + residuals[2 * i + 1] * residuals[2 * i + 1];
    }
    return std::sqrt(sum2 / std::max<size_t>(pairs.size(), 1));
}

bool lmSolve(const std::vector<Pair>& pairs, const FisheyeModel& base, std::vector<double>& p) {
    const double step[kNumParams] = {0.5, 0.5, 1.0, 1e-5, 1e-7, 0.05, 0.05, 0.05};
    double lambda = 1e-3;
    std::vector<double> r, rTrial;
    double cost = computeResiduals(pairs, p.data(), base, rTrial);
    cost *= cost;

    for (int iter = 0; iter < 100; ++iter) {
        const int n = static_cast<int>(pairs.size()) * 2;
        cv::Mat J(n, kNumParams, CV_64F);
        computeResiduals(pairs, p.data(), base, r);
        for (int pi = 0; pi < kNumParams; ++pi) {
            std::vector<double> pPlus = p, pMinus = p;
            pPlus[pi] += step[pi];
            pMinus[pi] -= step[pi];
            std::vector<double> rPlus, rMinus;
            computeResiduals(pairs, pPlus.data(), base, rPlus);
            computeResiduals(pairs, pMinus.data(), base, rMinus);
            for (int i = 0; i < n; ++i)
                J.at<double>(i, pi) = (rPlus[i] - rMinus[i]) / (2.0 * step[pi]);
        }

        cv::Mat JtJ = J.t() * J;
        cv::Mat Jtr = J.t() * cv::Mat(r, true);
        cv::Mat A = JtJ.clone();
        for (int i = 0; i < kNumParams; ++i) A.at<double>(i, i) *= (1.0 + lambda);
        for (int i = 0; i < kNumParams; ++i)
            if (std::abs(A.at<double>(i, i)) < 1e-12) A.at<double>(i, i) = 1e-12;

        cv::Mat delta;
        if (cv::solve(A, -Jtr, delta, cv::DECOMP_SVD)) {
            std::vector<double> pTrial(kNumParams);
            for (int i = 0; i < kNumParams; ++i) pTrial[i] = p[i] + delta.at<double>(i);
            const double newCost0 = computeResiduals(pairs, pTrial.data(), base, rTrial);
            const double newCost = newCost0 * newCost0;
            if (newCost < cost) {
                p = pTrial;
                cost = newCost;
                lambda = std::max(lambda * 0.5, 1e-9);
            } else {
                lambda *= 5.0;
                if (lambda > 1e9) break;
            }
        } else {
            lambda *= 10.0;
        }
        if (lambda > 1e9) break;
    }
    const double rms = computeResiduals(pairs, p.data(), base, r);
    return std::isfinite(rms);
}

void initializeFromPairs(const std::vector<Pair>& pairs, FisheyeModel& model) {
    double sumR = 0.0, sumTheta = 0.0;
    double sinRot = 0.0, cosRot = 0.0;
    for (const Pair& pr : pairs) {
        const double dx = pr.image.x - model.cx;
        const double dy = pr.image.y - model.cy;
        const double r = std::sqrt(dx * dx + dy * dy);
        const cv::Vec3d a = model.axis();
        cv::Vec3d xc, yc;
        model.cameraBasis(xc, yc);
        const double theta = std::acos(std::clamp(pr.dir.dot(a), -1.0, 1.0));
        if (theta < 1e-3 || r < 1e-3) continue;
        sumR += r;
        sumTheta += theta;
        const double psi = std::atan2(pr.dir.dot(yc), pr.dir.dot(xc));
        const double dRot = std::atan2(dy, dx) - psi;
        sinRot += std::sin(dRot);
        cosRot += std::cos(dRot);
    }
    if (sumTheta > 1e-6) model.f = sumR / sumTheta;
    model.rotDeg = std::atan2(sinRot, cosRot) / (M_PI / 180.0);
    model.k1 = 0.0;
    model.k2 = 0.0;
}

}

CalibResult calibrateWithStars(const std::vector<StarDetection>& detections,
                               const std::vector<CatalogStar>& catalog, const astro::Site& site,
                               double jd, const FisheyeModel& initial, double tolPx, int imgW,
                               int imgH) {
    CalibResult result;
    if (detections.size() < 8 || catalog.empty()) {
        result.error = "pas assez d'etoiles detectees ou catalogue vide";
        return result;
    }
    if (imgW <= 0) imgW = static_cast<int>(std::lround(initial.cx * 2));
    if (imgH <= 0) imgH = static_cast<int>(std::lround(initial.cy * 2));

    FisheyeModel model = initial;
    model.k1 = 0.0;
    model.k2 = 0.0;

    FisheyeModel bestModel = model;
    int bestCount = 0;
    double bestRms = 1e18;
    for (int rot = 0; rot < 360; rot += 10) {
        for (double scale : {0.85, 1.0, 1.2}) {
            FisheyeModel hyp = model;
            hyp.rotDeg = static_cast<double>(rot);
            hyp.f = initial.f * scale;
            const std::vector<Pair> predicted1 = predict(hyp, catalog, site, jd, imgW, imgH);
            std::vector<Pair> pairs1 = match(predicted1, detections, 45.0);
            if (pairs1.size() < 8) continue;
            initializeFromPairs(pairs1, hyp);
            const std::vector<Pair> predicted2 = predict(hyp, catalog, site, jd, imgW, imgH);
            std::vector<Pair> pairs2 = match(predicted2, detections, 30.0);
            if (static_cast<int>(pairs2.size()) < 8) continue;
            std::vector<double> p2 = modelToParams(hyp);
            std::vector<double> res2;
            const double rms2 = computeResiduals(pairs2, p2.data(), initial, res2);
            if (static_cast<int>(pairs2.size()) > bestCount + 2 ||
                (static_cast<int>(pairs2.size()) >= bestCount && rms2 < bestRms)) {
                bestCount = static_cast<int>(pairs2.size());
                bestRms = rms2;
                bestModel = hyp;
            }
        }
    }
    if (bestCount < 8) {
        result.error = "aucune hypothese viable : verifier site/date/FOV initiale";
        return result;
    }
    model = bestModel;

    const double tols[3] = {40.0, 25.0, 15.0};
    std::vector<Pair> pairs;

    for (int round = 0; round < 3; ++round) {
        const std::vector<Pair> predicted = predict(model, catalog, site, jd, imgW, imgH);
        pairs = match(predicted, detections, tols[round]);
        if (pairs.size() < 10) {
            result.error = "appariement insuffisant (" + std::to_string(pairs.size()) +
                           " etoiles) : verifier site/date/FOV initiale";
            return result;
        }
        initializeFromPairs(pairs, model);
        std::vector<double> p = modelToParams(model);
        if (!lmSolve(pairs, initial, p)) {
            result.error = "la minimisation a echoue";
            return result;
        }
        model = paramsToModel(p.data(), initial);

        std::vector<double> residuals;
        const double rms = computeResiduals(pairs, p.data(), initial, residuals);
        if (round == 2 || rms < 1.0) break;
    }

    std::vector<double> p = modelToParams(model);
    for (int trim = 0; trim < 2; ++trim) {
        std::vector<double> residuals;
        const double rms = computeResiduals(pairs, p.data(), initial, residuals);
        std::vector<Pair> kept;
        for (size_t i = 0; i < pairs.size(); ++i) {
            const double d = std::hypot(residuals[2 * i], residuals[2 * i + 1]);
            if (d < 3.0 * std::max(rms, 0.5)) kept.push_back(pairs[i]);
        }
        if (kept.size() < 8 || kept.size() == pairs.size()) break;
        pairs = kept;
        if (!lmSolve(pairs, initial, p)) break;
        model = paramsToModel(p.data(), initial);
    }

    std::vector<double> residuals;
    result.rmsPx = computeResiduals(pairs, p.data(), initial, residuals);
    result.model = model;
    result.matched = static_cast<int>(pairs.size());
    result.ok = result.rmsPx < 10.0 && result.matched >= 8;
    if (!result.ok)
        result.error = "rms trop eleve (" + std::to_string(result.rmsPx) + " px)";
    return result;
}
