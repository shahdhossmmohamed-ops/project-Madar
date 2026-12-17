// ============================================================================
//  demo_data.cpp  --  SYNTHETIC demonstration catalogue.
//
//  IMPORTANT: none of these objects are real.  The generator mimics the broad
//  structure of the real catalogue (a few mega-constellation shells, debris
//  clouds, rocket bodies, a GEO belt, navigation satellites, a Molniya group)
//  so the data structures have realistic work to do.  A handful of "test
//  encounters" are deliberately constructed so that the conjunction screening
//  has something to find; they are named TEST-ENCOUNTER-n.
//  Real data can be loaded from a CelesTrak/Space-Track TLE file instead.
// ============================================================================
#include <cmath>
#include <cstdint>
#include <cstdio>

#include "catalog.hpp"

using namespace orbit;

namespace {

struct Rng {
    uint64_t s;
    explicit Rng(uint64_t seed) : s(seed * 2685821657736338717ULL + 88172645463325252ULL) {}
    uint64_t next() {
        s ^= s >> 12;
        s ^= s << 25;
        s ^= s >> 27;
        return s * 2685821657736338717ULL;
    }
    double uni() { return static_cast<double>(next() >> 11) / 9007199254740992.0; }  // [0,1)
    double range(double a, double b) { return a + (b - a) * uni(); }
    double gauss() {
        double u1 = uni() + 1e-12, u2 = uni();
        return std::sqrt(-2.0 * std::log(u1)) * std::cos(kTwoPi * u2);
    }
};

double revPerDayFromAlt(double altKm) {
    double a = kEarthRadius + altKm;
    double nRadS = std::sqrt(kMu / (a * a * a));
    return nRadS * 86400.0 / kTwoPi;
}

double wrapDeg(double d) {
    d = std::fmod(d, 360.0);
    if (d < 0) d += 360.0;
    return d;
}

struct Builder {
    Catalog& cat;
    double epoch;
    int nextId;
    size_t target;

    bool full() const { return cat.size() >= target; }

    int add(const std::string& name, ObjType type, bool constellation, double inc, double raan,
            double ecc, double argp, double ma, double altKm) {
        if (full()) return -1;
        SpaceObject o;
        o.id = nextId;
        o.name = name;
        o.type = type;
        o.constellation = constellation;
        o.radiusM = defaultRadiusM(type);
        o.el.incDeg = inc < 0 ? 0 : (inc > 179.9 ? 179.9 : inc);
        o.el.raanDeg = wrapDeg(raan);
        o.el.ecc = ecc < 0 ? 0 : ecc;
        o.el.argpDeg = wrapDeg(argp);
        o.el.meanAnomDeg = wrapDeg(ma);
        o.el.meanMotion = revPerDayFromAlt(altKm);
        o.el.epochUnixMin = epoch;
        Result r = cat.add(o);
        if (!r.ok()) return -1;
        return nextId++;
    }
};

}  // namespace

size_t generateDemoCatalog(Catalog& cat, int count, unsigned seed, double epochUnixMin) {
    if (count < 60) count = 60;
    if (count > 40000) count = 40000;
    Rng rng(seed ? seed : 1u);
    Builder b{cat, epochUnixMin, 900001, cat.size() + static_cast<size_t>(count)};
    char nm[64];
    const double N = count;

    // --- mega-constellation shells ------------------------------------------
    int nStar1 = static_cast<int>(0.30 * N), planes1 = 24;
    for (int i = 0; i < nStar1; ++i) {
        std::snprintf(nm, sizeof nm, "DEMOSTAR-%04d", i + 1);
        int plane = i % planes1, slot = i / planes1, per = (nStar1 + planes1 - 1) / planes1;
        // Walker-delta phasing: satellites are spread evenly, so the shell is collision-free by design
        b.add(nm, ObjType::ActiveSat, true, 53.0, plane * 360.0 / planes1, 0.0001, 0.0,
              360.0 * slot / per + 360.0 * plane / (planes1 * per) + rng.gauss() * 0.01, 550.0);
    }
    int nStar2 = static_cast<int>(0.06 * N), planes2 = 12;
    for (int i = 0; i < nStar2; ++i) {
        std::snprintf(nm, sizeof nm, "DEMOSTAR-%04d", nStar1 + i + 1);
        int plane = i % planes2, slot = i / planes2, per = (nStar2 + planes2 - 1) / planes2;
        b.add(nm, ObjType::ActiveSat, true, 70.0, plane * 360.0 / planes2, 0.0002, 0.0,
              360.0 * slot / per + 360.0 * plane / (planes2 * per) + rng.gauss() * 0.01, 570.0);
    }
    int nNet = static_cast<int>(0.05 * N), planesN = 12;
    for (int i = 0; i < nNet; ++i) {
        std::snprintf(nm, sizeof nm, "DEMONET-%04d", i + 1);
        int plane = i % planesN, slot = i / planesN, per = (nNet + planesN - 1) / planesN;
        b.add(nm, ObjType::ActiveSat, true, 87.9, plane * 15.0, 0.0002, 0.0,
              360.0 * slot / per + 360.0 * plane / (planesN * per) + rng.gauss() * 0.01, 1200.0);
    }

    // --- Earth observation (sun-synchronous) and stations -------------------
    int nEO = static_cast<int>(0.03 * N);
    for (int i = 0; i < nEO; ++i) {
        std::snprintf(nm, sizeof nm, "DEMO-EO-%04d", i + 1);
        double alt = rng.range(650, 820);
        b.add(nm, ObjType::ActiveSat, false, 98.0 + (alt - 650) * 0.0045 + rng.gauss() * 0.05, rng.range(0, 360),
              0.001 * rng.uni(), rng.range(0, 360), rng.range(0, 360), alt);
    }
    b.add("DEMO STATION ALPHA", ObjType::ActiveSat, false, 51.64, 120.0, 0.0006, 90.0, 10.0, 415.0);
    b.add("DEMO STATION BETA", ObjType::ActiveSat, false, 41.5, 300.0, 0.0008, 40.0, 200.0, 385.0);

    // --- debris clouds -------------------------------------------------------
    struct Cloud { const char* name; double frac, alt, altSpread, inc, incSpread, raanCenter, raanSpread; };
    const Cloud clouds[] = {
        {"BREAKUP-A DEB", 0.10, 850, 35, 98.8, 0.3, 120, 70},
        {"BREAKUP-B DEB", 0.04, 790, 45, 86.4, 0.5, 200, 90},
        {"BREAKUP-B DEB", 0.03, 790, 45, 74.0, 0.5, 20, 90},
        {"BREAKUP-C DEB", 0.04, 470, 25, 82.6, 0.4, 300, 60},
        {"BREAKUP-D DEB", 0.04, 900, 60, 71.0, 0.6, 60, 120},
    };
    for (size_t c = 0; c < sizeof(clouds) / sizeof(clouds[0]); ++c) {
        int n = static_cast<int>(clouds[c].frac * N);
        for (int i = 0; i < n; ++i) {
            double e = std::fabs(rng.gauss()) * 0.002;
            b.add(clouds[c].name, ObjType::Debris, false, clouds[c].inc + rng.gauss() * clouds[c].incSpread,
                  clouds[c].raanCenter + rng.gauss() * clouds[c].raanSpread, e, rng.range(0, 360),
                  rng.range(0, 360), clouds[c].alt + rng.gauss() * clouds[c].altSpread);
        }
    }
    int nGen = static_cast<int>(0.08 * N);
    for (int i = 0; i < nGen; ++i) {
        double inc = std::acos(1.0 - 2.0 * rng.uni()) * 180.0 / kPi * 0.6 + rng.range(0, 40);
        b.add("UNKNOWN DEB", ObjType::Debris, false, inc, rng.range(0, 360), std::fabs(rng.gauss()) * 0.004,
              rng.range(0, 360), rng.range(0, 360), rng.range(320, 1500));
    }

    // --- rocket bodies -------------------------------------------------------
    int nRB = static_cast<int>(0.05 * N);
    for (int i = 0; i < nRB; ++i) {
        std::snprintf(nm, sizeof nm, "DEMO R/B (%c%d)", 'A' + (i % 26), i / 26 + 1);
        b.add(nm, ObjType::RocketBody, false, rng.range(50, 99), rng.range(0, 360), std::fabs(rng.gauss()) * 0.003,
              rng.range(0, 360), rng.range(0, 360), rng.range(420, 1000));
    }

    // --- GEO belt, navigation (MEO) and Molniya (HEO) -------------------------
    int nGEO = static_cast<int>(0.04 * N);
    for (int i = 0; i < nGEO; ++i) {
        std::snprintf(nm, sizeof nm, "DEMO-GEO-%03d", i + 1);
        SpaceObject o;
        o.id = b.nextId;
        o.name = nm;
        o.type = (i % 9 == 0) ? ObjType::Debris : ObjType::ActiveSat;
        if (o.type == ObjType::Debris) o.name += " DEB";
        o.radiusM = defaultRadiusM(o.type);
        o.el.incDeg = std::fabs(rng.gauss()) * 3.0;
        o.el.raanDeg = rng.range(0, 360);
        o.el.ecc = std::fabs(rng.gauss()) * 0.0003;
        o.el.argpDeg = rng.range(0, 360);
        o.el.meanAnomDeg = rng.range(0, 360);
        o.el.meanMotion = 1.0027 + rng.gauss() * 0.0002;
        o.el.epochUnixMin = epochUnixMin;
        if (!b.full() && cat.add(o).ok()) ++b.nextId;
    }
    for (int i = 0; i < 30; ++i) {
        std::snprintf(nm, sizeof nm, "DEMO-NAV-%02d", i + 1);
        b.add(nm, ObjType::ActiveSat, false, 55.0, (i % 6) * 60.0, 0.002, rng.range(0, 360), rng.range(0, 360), 20200.0);
    }
    for (int i = 0; i < 6; ++i) {
        std::snprintf(nm, sizeof nm, "DEMO-MOLNIYA-%d", i + 1);
        SpaceObject o;
        o.id = b.nextId;
        o.name = nm;
        o.type = ObjType::ActiveSat;
        o.radiusM = 2.0;
        o.el.incDeg = 63.4;
        o.el.raanDeg = i * 60.0;
        o.el.ecc = 0.74;
        o.el.argpDeg = 270.0;
        o.el.meanAnomDeg = rng.range(0, 360);
        o.el.meanMotion = 2.006;
        o.el.epochUnixMin = epochUnixMin;
        if (!b.full() && cat.add(o).ok()) ++b.nextId;
    }

    // --- objects close to re-entry (for the re-entry watch) -------------------
    for (int i = 0; i < 6; ++i) {
        std::snprintf(nm, sizeof nm, "DEMO DECAY-%02d %s", i + 1, (i % 2) ? "DEB" : "R/B");
        b.add(nm, (i % 2) ? ObjType::Debris : ObjType::RocketBody, false, rng.range(40, 98), rng.range(0, 360), 0.0005,
              rng.range(0, 360), rng.range(0, 360), rng.range(185, 262));
    }

    // --- test encounters: debris placed to cross an active LEO satellite -----
    {
        int made = 0;
        for (int tries = 0; tries < 400 && made < 6; ++tries) {
            int slot = static_cast<int>(rng.uni() * cat.slotCount());
            if (slot >= static_cast<int>(cat.slotCount())) continue;
            const SpaceObject& A = cat.at(slot);
            if (!A.alive || A.orbitClass != OrbitClass::LEO || A.el.ecc > 0.01 || A.type != ObjType::ActiveSat) continue;

            double T = rng.range(120.0, 1200.0);                  // minutes after epoch
            StateVector sA = propagate(A, epochUnixMin + T);
            double r = norm(sA.r);
            double px = sA.r.x / r, py = sA.r.y / r, pz = sA.r.z / r;

            double iBdeg = A.el.incDeg + (rng.uni() < 0.5 ? -1 : 1) * rng.range(25, 60);
            if (iBdeg < 15) iBdeg += 90;
            if (iBdeg > 165) iBdeg -= 90;
            double minI = std::asin(std::fabs(pz)) / kDeg2Rad + 6.0;  // plane must reach this latitude
            if (iBdeg < 90 && iBdeg < minI) iBdeg = minI;
            if (iBdeg > 90 && 180.0 - iBdeg < minI) iBdeg = 180.0 - minI;
            double iB = iBdeg * kDeg2Rad;
            double sinU = pz / std::sin(iB);
            if (std::fabs(sinU) > 0.999) continue;
            double u = std::asin(sinU);
            double Om = std::atan2(py, px) - std::atan2(std::sin(u) * std::cos(iB), std::cos(u));

            double delta = rng.range(0.3, 2.5) * (rng.uni() < 0.5 ? -1 : 1);
            double altB = r + delta - kEarthRadius;

            SpaceObject tmp;  // only used to read the J2 drift rates of the new orbit
            tmp.el.incDeg = iBdeg;
            tmp.el.ecc = 0.0;
            tmp.el.meanMotion = revPerDayFromAlt(altB);
            deriveParameters(tmp);

            double raan0 = Om - tmp.raanDot * T;
            double M0 = u - (tmp.argpDot + tmp.mDot) * T;
            std::snprintf(nm, sizeof nm, "TEST-ENCOUNTER-%d DEB", made + 1);
            if (b.add(nm, ObjType::Debris, false, iBdeg, wrapDeg(raan0 / kDeg2Rad), 0.0, 0.0,
                      wrapDeg(M0 / kDeg2Rad), altB) > 0)
                ++made;
        }
    }

    // --- top up with generic debris so the requested size is reached ---------
    while (!b.full()) {
        b.add("UNKNOWN DEB", ObjType::Debris, false, rng.range(0, 100), rng.range(0, 360), std::fabs(rng.gauss()) * 0.004,
              rng.range(0, 360), rng.range(0, 360), rng.range(350, 1400));
    }
    return cat.size();
}
