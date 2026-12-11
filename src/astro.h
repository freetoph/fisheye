#pragma once

#include <opencv2/core.hpp>

namespace astro {

constexpr double kPi = 3.14159265358979323846;
constexpr double kDeg = kPi / 180.0;

struct Site {
    double latDeg = 0.0;
    double lonEastDeg = 0.0;
};

double julianDayUTC(int year, int month, int day, int hour, int minute, double second);

double lstDeg(double jd, double lonEastDeg);

void precessionJ2000ToDate(double jd, double m[3][3]);

struct AltAz {
    double altDeg;
    double azDeg;
};

AltAz raDecJ2000ToAltAz(double raDeg, double decDeg, double jd, const Site& site);

cv::Vec3d altAzToDir(double altDeg, double azDeg);
void dirToAltAz(const cv::Vec3d& dir, double& altDeg, double& azDeg);

}
