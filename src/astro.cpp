#include "astro.h"

#include <algorithm>
#include <cmath>

namespace astro {

namespace {

void matMul(const double a[3][3], const double b[3][3], double out[3][3]) {
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            double s = 0.0;
            for (int k = 0; k < 3; ++k) s += a[i][k] * b[k][j];
            out[i][j] = s;
        }
    }
}

double wrap360(double deg) {
    double d = std::fmod(deg, 360.0);
    return d < 0.0 ? d + 360.0 : d;
}

}

double julianDayUTC(int year, int month, int day, int hour, int minute, double second) {
    int y = year;
    int m = month;
    if (m <= 2) {
        y -= 1;
        m += 12;
    }
    const int a = y / 100;
    const int b = 2 - a + a / 4;
    const double jd = std::floor(365.25 * (y + 4716)) + std::floor(30.6001 * (m + 1)) +
                      day + b - 1524.5;
    return jd + (hour + minute / 60.0 + second / 3600.0) / 24.0;
}

double lstDeg(double jd, double lonEastDeg) {
    const double t = (jd - 2451545.0) / 36525.0;
    double gmst = 280.46061837 + 360.98564736629 * (jd - 2451545.0) + 0.000387933 * t * t -
                  t * t * t / 38710000.0;
    return wrap360(gmst + lonEastDeg);
}

void precessionJ2000ToDate(double jd, double m[3][3]) {
    const double t = (jd - 2451545.0) / 36525.0;
    const double zeta = (2306.2181 * t + 0.30188 * t * t + 0.017998 * t * t * t) * (kPi / 648000.0);
    const double z = (2306.2181 * t + 1.09468 * t * t + 0.018203 * t * t * t) * (kPi / 648000.0);
    const double theta = (2004.3109 * t - 0.42665 * t * t - 0.041833 * t * t * t) * (kPi / 648000.0);

    const double a = -zeta;
    double rx[3][3] = {{1, 0, 0},
                       {0, std::cos(a), std::sin(a)},
                       {0, -std::sin(a), std::cos(a)}};

    const double b = theta;
    double ry[3][3] = {{std::cos(b), 0, -std::sin(b)},
                       {0, 1, 0},
                       {std::sin(b), 0, std::cos(b)}};

    const double c = -z;
    double rz[3][3] = {{std::cos(c), std::sin(c), 0},
                       {-std::sin(c), std::cos(c), 0},
                       {0, 0, 1}};

    double tmp[3][3];
    matMul(rz, ry, tmp);
    matMul(tmp, rx, m);
}

AltAz raDecJ2000ToAltAz(double raDeg, double decDeg, double jd, const Site& site) {
    double prec[3][3];
    precessionJ2000ToDate(jd, prec);

    const double ra = raDeg * kDeg;
    const double dec = decDeg * kDeg;
    const double rJ2000[3] = {std::cos(dec) * std::cos(ra), std::cos(dec) * std::sin(ra),
                              std::sin(dec)};

    double rDate[3] = {0.0, 0.0, 0.0};
    for (int i = 0; i < 3; ++i)
        for (int k = 0; k < 3; ++k) rDate[i] += prec[i][k] * rJ2000[k];

    const double raDate = std::atan2(rDate[1], rDate[0]) / kDeg;
    const double decDate = std::asin(std::clamp(rDate[2], -1.0, 1.0)) / kDeg;

    const double lst = lstDeg(jd, site.lonEastDeg);
    double h = (lst - raDate) * kDeg;
    const double phi = site.latDeg * kDeg;
    const double d = decDate * kDeg;

    const double sinAlt = std::sin(d) * std::sin(phi) + std::cos(d) * std::cos(phi) * std::cos(h);
    const double alt = std::asin(std::clamp(sinAlt, -1.0, 1.0)) / kDeg;
    double az = std::atan2(std::sin(h), std::cos(h) * std::sin(phi) - std::tan(d) * std::cos(phi));
    az = wrap360(az / kDeg + 180.0);
    return {alt, az};
}

cv::Vec3d altAzToDir(double altDeg, double azDeg) {
    const double a = altDeg * kDeg;
    const double z = azDeg * kDeg;
    return {std::cos(a) * std::sin(z), std::cos(a) * std::cos(z), std::sin(a)};
}

void dirToAltAz(const cv::Vec3d& dir, double& altDeg, double& azDeg) {
    altDeg = std::asin(std::clamp(dir[2], -1.0, 1.0)) / kDeg;
    azDeg = wrap360(std::atan2(dir[0], dir[1]) / kDeg);
}

}
