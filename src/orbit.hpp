// ============================================================================
//  orbit.hpp  --  Space-object model and a simplified orbit propagator.
//
//  PROPAGATION MODEL (be honest in the report!):
//    Two-body Kepler motion + the first-order secular J2 drift of the node
//    (RAAN), the argument of perigee and the mean anomaly.  This is NOT SGP4:
//    it ignores drag, lunar/solar gravity and short-period terms.  It is good
//    enough to demonstrate the data structures and to compare objects over a
//    few days, not for operational conjunction assessment.
//
//  Units: kilometres, kilometres/second, minutes (since 1970-01-01 UTC for
//  absolute times), degrees only at the input/output boundary.
// ============================================================================
#pragma once
#include <string>

namespace orbit {

constexpr double kPi = 3.14159265358979323846;
constexpr double kTwoPi = 2.0 * kPi;
constexpr double kDeg2Rad = kPi / 180.0;
constexpr double kMu = 398600.4418;        // km^3 / s^2
constexpr double kEarthRadius = 6378.137;  // km (equatorial)
constexpr double kJ2 = 1.08262668e-3;

struct Vec3 {
    double x, y, z;
};

inline Vec3 operator-(const Vec3& a, const Vec3& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
double norm(const Vec3& v);

struct StateVector {
    Vec3 r;  // position, km (inertial frame)
    Vec3 v;  // velocity, km/s
};

}  // namespace orbit

enum class ObjType : int { ActiveSat = 0, Debris = 1, RocketBody = 2 };
enum class OrbitClass : int { LEO = 0, MEO = 1, GEO = 2, HEO = 3 };

const char* objTypeName(ObjType t);
const char* orbitClassName(OrbitClass c);

// Orbital elements exactly as a TLE gives them.
struct Elements {
    double incDeg = 0;          // inclination
    double raanDeg = 0;         // right ascension of the ascending node
    double ecc = 0;             // eccentricity
    double argpDeg = 0;         // argument of perigee
    double meanAnomDeg = 0;     // mean anomaly at epoch
    double meanMotion = 15;     // revolutions per day
    double epochUnixMin = 0;    // epoch, minutes since 1970-01-01 UTC
};

struct SpaceObject {
    int id = 0;                         // NORAD catalogue number
    std::string name;
    ObjType type = ObjType::ActiveSat;
    bool constellation = false;         // member of a mega-constellation
    double radiusM = 1.0;               // hard-body radius used for Pc, metres
    Elements el;

    // ---- derived (filled by deriveParameters) -----------------------------
    double a = 0;            // semi-major axis, km
    double n = 0;            // mean motion, rad/min
    double p = 0;            // semi-latus rectum, km
    double sqrtOmE2 = 1;     // sqrt(1 - e^2)
    double cosI = 1, sinI = 0;
    double raanDot = 0;      // rad/min  (J2 secular)
    double argpDot = 0;      // rad/min
    double mDot = 0;         // rad/min
    double perigeeAlt = 0;   // km above the equatorial radius
    double apogeeAlt = 0;
    double periodMin = 0;
    OrbitClass orbitClass = OrbitClass::LEO;
    bool alive = true;       // false once removed from the catalogue
};

double defaultRadiusM(ObjType t);

// Checks the elements.  Returns an empty string when valid, otherwise a short
// English description of the first problem found.
std::string validateObject(const SpaceObject& o);

// Computes every derived field.  Call only after validateObject() succeeded.
void deriveParameters(SpaceObject& o);

// Position/velocity at an absolute time (minutes since 1970-01-01 UTC).
orbit::StateVector propagate(const SpaceObject& o, double unixMin);

// Days since 1970-01-01 for a civil date (proleptic Gregorian).
long long daysFromCivil(int y, int m, int d);
