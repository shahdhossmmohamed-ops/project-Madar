#include "orbit.hpp"

#include <cmath>
#include <cstdio>

namespace orbit {
double norm(const Vec3& v) { return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); }
}  // namespace orbit

using namespace orbit;

const char* objTypeName(ObjType t) {
    switch (t) {
        case ObjType::ActiveSat: return "ACTIVE";
        case ObjType::Debris: return "DEBRIS";
        case ObjType::RocketBody: return "ROCKET_BODY";
    }
    return "?";
}

const char* orbitClassName(OrbitClass c) {
    switch (c) {
        case OrbitClass::LEO: return "LEO";
        case OrbitClass::MEO: return "MEO";
        case OrbitClass::GEO: return "GEO";
        case OrbitClass::HEO: return "HEO";
    }
    return "?";
}

double defaultRadiusM(ObjType t) {
    switch (t) {
        case ObjType::ActiveSat: return 2.0;
        case ObjType::RocketBody: return 2.5;
        case ObjType::Debris: return 0.3;
    }
    return 1.0;
}

long long daysFromCivil(int y, int m, int d) {
    // Howard Hinnant's days_from_civil algorithm.
    y -= m <= 2;
    long long era = (y >= 0 ? y : y - 399) / 400;
    unsigned yoe = static_cast<unsigned>(y - era * 400);
    unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + static_cast<long long>(doe) - 719468;
}

std::string validateObject(const SpaceObject& o) {
    const Elements& e = o.el;
    char buf[160];
    if (o.id <= 0) return "Object id must be a positive integer.";
    if (o.name.empty()) return "Object name must not be empty.";
    if (!std::isfinite(e.incDeg) || e.incDeg < 0 || e.incDeg > 180) return "Inclination must be between 0 and 180 degrees.";
    if (!std::isfinite(e.raanDeg) || e.raanDeg < 0 || e.raanDeg >= 360) return "RAAN must be in [0, 360) degrees.";
    if (!std::isfinite(e.ecc) || e.ecc < 0 || e.ecc >= 0.95) return "Eccentricity must be in [0, 0.95).";
    if (!std::isfinite(e.argpDeg) || e.argpDeg < 0 || e.argpDeg >= 360) return "Argument of perigee must be in [0, 360) degrees.";
    if (!std::isfinite(e.meanAnomDeg) || e.meanAnomDeg < 0 || e.meanAnomDeg >= 360) return "Mean anomaly must be in [0, 360) degrees.";
    if (!std::isfinite(e.meanMotion) || e.meanMotion < 0.5 || e.meanMotion > 17.0) return "Mean motion must be between 0.5 and 17 revolutions/day.";
    if (!std::isfinite(o.radiusM) || o.radiusM <= 0 || o.radiusM > 100) return "Object radius must be between 0 and 100 metres.";
    // Altitude sanity (needs the derived values, so recompute locally).
    double n = e.meanMotion * kTwoPi / 1440.0;
    double a = std::cbrt(kMu * 3600.0 / (n * n));
    double perigee = a * (1 - e.ecc) - kEarthRadius;
    if (perigee < 80.0) {
        std::snprintf(buf, sizeof buf, "Perigee altitude %.1f km is below 80 km (object would already have re-entered).", perigee);
        return buf;
    }
    return "";
}

void deriveParameters(SpaceObject& o) {
    const Elements& e = o.el;
    o.n = e.meanMotion * kTwoPi / 1440.0;                 // rad/min
    o.a = std::cbrt(kMu * 3600.0 / (o.n * o.n));          // mu in km^3/min^2
    o.p = o.a * (1.0 - e.ecc * e.ecc);
    o.sqrtOmE2 = std::sqrt(1.0 - e.ecc * e.ecc);
    double inc = e.incDeg * kDeg2Rad;
    o.cosI = std::cos(inc);
    o.sinI = std::sin(inc);

    double k = kJ2 * (kEarthRadius / o.p) * (kEarthRadius / o.p);
    o.raanDot = -1.5 * k * o.n * o.cosI;
    o.argpDot = 0.75 * k * o.n * (5.0 * o.cosI * o.cosI - 1.0);
    o.mDot = o.n * (1.0 + 0.75 * k * o.sqrtOmE2 * (3.0 * o.cosI * o.cosI - 1.0));

    o.perigeeAlt = o.a * (1.0 - e.ecc) - kEarthRadius;
    o.apogeeAlt = o.a * (1.0 + e.ecc) - kEarthRadius;
    o.periodMin = kTwoPi / o.n;

    if (e.ecc > 0.25 && o.apogeeAlt > 2000.0)
        o.orbitClass = OrbitClass::HEO;
    else if (o.periodMin < 128.0)
        o.orbitClass = OrbitClass::LEO;
    else if (o.periodMin < 1400.0)
        o.orbitClass = OrbitClass::MEO;
    else if (o.periodMin <= 1500.0)
        o.orbitClass = OrbitClass::GEO;
    else
        o.orbitClass = OrbitClass::HEO;
}

// Newton iteration for Kepler's equation  E - e sin E = M.
static double solveKepler(double M, double e) {
    M = std::fmod(M, kTwoPi);
    if (M < 0) M += kTwoPi;
    double E = (e < 0.8) ? M : kPi;
    for (int i = 0; i < 30; ++i) {
        double f = E - e * std::sin(E) - M;
        double d = f / (1.0 - e * std::cos(E));
        E -= d;
        if (std::fabs(d) < 1e-12) break;
    }
    return E;
}

StateVector propagate(const SpaceObject& o, double unixMin) {
    const Elements& el = o.el;
    double t = unixMin - el.epochUnixMin;  // minutes since the element epoch

    double M = el.meanAnomDeg * kDeg2Rad + o.mDot * t;
    double raan = el.raanDeg * kDeg2Rad + o.raanDot * t;
    double w = el.argpDeg * kDeg2Rad + o.argpDot * t;

    double E = solveKepler(M, el.ecc);
    double cosE = std::cos(E), sinE = std::sin(E);
    double rr = 1.0 - el.ecc * cosE;
    double xp = o.a * (cosE - el.ecc);
    double yp = o.a * o.sqrtOmE2 * sinE;
    double Edot = (o.mDot / 60.0) / rr;  // rad/s
    double vxp = -o.a * sinE * Edot;
    double vyp = o.a * o.sqrtOmE2 * cosE * Edot;

    double cO = std::cos(raan), sO = std::sin(raan);
    double cw = std::cos(w), sw = std::sin(w);
    double ci = o.cosI, si = o.sinI;

    // rotation perifocal -> inertial
    double r11 = cO * cw - sO * sw * ci, r12 = -cO * sw - sO * cw * ci;
    double r21 = sO * cw + cO * sw * ci, r22 = -sO * sw + cO * cw * ci;
    double r31 = sw * si, r32 = cw * si;

    StateVector s;
    s.r = {r11 * xp + r12 * yp, r21 * xp + r22 * yp, r31 * xp + r32 * yp};
    s.v = {r11 * vxp + r12 * vyp, r21 * vxp + r22 * vyp, r31 * vxp + r32 * vyp};
    return s;
}
