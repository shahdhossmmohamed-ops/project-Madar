// ============================================================================
//  main.cpp  --  Console version of the Orbital Debris Tracker.
//  Menu-driven: add / delete / edit / search / sort / altitude query /
//  conjunction screening / pair probability / statistics / data structure info.
//  All input is validated; empty-catalogue and not-found cases are reported
//  with a message instead of crashing.
// ============================================================================
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

#include "catalog.hpp"
#include "conjunction.hpp"

static double nowUnixMin() { return static_cast<double>(std::time(nullptr)) / 60.0; }

static std::string utc(double unixMin) {
    std::time_t t = static_cast<std::time_t>(unixMin * 60.0);
    char buf[40];
    std::tm* g = std::gmtime(&t);
    std::strftime(buf, sizeof buf, "%Y-%m-%d %H:%M:%S UTC", g);
    return buf;
}

// ---- validated input helpers (loop until the user types something valid) ----
static std::string readLine(const std::string& prompt) {
    std::cout << prompt;
    std::string s;
    if (!std::getline(std::cin, s)) std::exit(0);
    return s;
}

static bool readDouble(const std::string& prompt, double lo, double hi, double& out) {
    for (int tries = 0; tries < 5; ++tries) {
        std::string s = readLine(prompt);
        char* end = nullptr;
        double v = std::strtod(s.c_str(), &end);
        if (!s.empty() && end && *end == '\0' && v >= lo && v <= hi) { out = v; return true; }
        std::cout << "  Invalid number. Please enter a value between " << lo << " and " << hi << ".\n";
    }
    return false;
}

static bool readInt(const std::string& prompt, int lo, int hi, int& out) {
    double v = 0;
    if (!readDouble(prompt, lo, hi, v)) return false;
    out = static_cast<int>(v);
    return v == out;
}

static void printObject(const SpaceObject& o) {
    std::printf("  %-7d %-26s %-11s %-4s perigee %8.1f km  apogee %8.1f km  period %8.2f min  inc %6.2f\n", o.id,
                o.name.c_str(), objTypeName(o.type), orbitClassName(o.orbitClass), o.perigeeAlt, o.apogeeAlt,
                o.periodMin, o.el.incDeg);
}

static bool readObject(SpaceObject& o, bool askId) {
    if (askId) {
        if (!readInt("  NORAD id (1..999999999): ", 1, 999999999, o.id)) return false;
    }
    o.name = readLine("  Name: ");
    if (o.name.empty()) { std::cout << "  Name must not be empty.\n"; return false; }
    int type = 0;
    if (!readInt("  Type (0=active satellite, 1=debris, 2=rocket body): ", 0, 2, type)) return false;
    o.type = static_cast<ObjType>(type);
    o.constellation = looksLikeConstellation(o.name);
    o.radiusM = defaultRadiusM(o.type);
    if (!readDouble("  Inclination (deg, 0..180): ", 0, 180, o.el.incDeg)) return false;
    if (!readDouble("  RAAN (deg, 0..359.99): ", 0, 359.999, o.el.raanDeg)) return false;
    if (!readDouble("  Eccentricity (0..0.94): ", 0, 0.94, o.el.ecc)) return false;
    if (!readDouble("  Argument of perigee (deg): ", 0, 359.999, o.el.argpDeg)) return false;
    if (!readDouble("  Mean anomaly (deg): ", 0, 359.999, o.el.meanAnomDeg)) return false;
    if (!readDouble("  Mean motion (rev/day, 0.5..17): ", 0.5, 17, o.el.meanMotion)) return false;
    o.el.epochUnixMin = nowUnixMin();
    return true;
}

static void showList(const ds::DynArray<int>& slots, const Catalog& cat, size_t limit) {
    for (size_t i = 0; i < slots.size() && i < limit; ++i) printObject(cat.at(slots[i]));
    if (slots.size() > limit) std::printf("  ... and %zu more\n", slots.size() - limit);
}

static void menu() {
    std::cout << "\n================ MADAR  -  Orbital Debris Tracker (console) ================\n"
                 " 1  Add object              6  Altitude range query (AVL tree)\n"
                 " 2  Delete object           7  Screen conjunctions (hash grid + heap)\n"
                 " 3  Edit object             8  Collision probability for two objects\n"
                 " 4  Search (id or name)     9  Statistics and data-structure state\n"
                 " 5  Sort & list (QuickSort) 10 Load TLE file     11 Load demo data\n"
                 " 0  Exit\n";
}

int main(int argc, char** argv) {
    Catalog cat;
    if (argc > 1) {
        std::ifstream f(argv[1]);
        if (f) {
            std::stringstream ss;
            ss << f.rdbuf();
            LoadReport r = loadTleText(cat, ss.str());
            std::printf("Loaded %zu objects from %s (%zu rejected).\n", r.added, argv[1], r.rejected);
        } else {
            std::printf("Could not open %s.\n", argv[1]);
        }
    }
    if (cat.size() == 0) {
        generateDemoCatalog(cat, 2000, 42, nowUnixMin());
        std::cout << "No file given: generated 2000 SYNTHETIC demo objects (not real data).\n";
    }

    for (;;) {
        menu();
        int choice = -1;
        if (!readInt("Choice: ", 0, 11, choice)) { std::cout << "Too many invalid entries - bye.\n"; return 1; }
        if (choice == 0) break;

        if (choice == 1) {
            SpaceObject o;
            if (readObject(o, true)) std::cout << "  -> " << cat.add(o).message << "\n";
        } else if (choice == 2) {
            int id = 0;
            if (cat.size() == 0) { std::cout << "  The catalogue is empty.\n"; continue; }
            if (readInt("  NORAD id to delete: ", 1, 999999999, id)) std::cout << "  -> " << cat.remove(id).message << "\n";
        } else if (choice == 3) {
            int id = 0;
            if (cat.size() == 0) { std::cout << "  The catalogue is empty.\n"; continue; }
            if (!readInt("  NORAD id to edit: ", 1, 999999999, id)) continue;
            if (!cat.find(id)) { std::cout << "  No object with id " << id << ".\n"; continue; }
            SpaceObject o;
            o.id = id;
            if (readObject(o, false)) std::cout << "  -> " << cat.update(id, o).message << "\n";
        } else if (choice == 4) {
            ds::DynArray<int> hits;
            cat.search(readLine("  Search text or id: "), 25, hits);
            if (hits.empty()) std::cout << "  No matches.\n";
            else showList(hits, cat, 25);
        } else if (choice == 5) {
            int key = 0, dir = 0;
            if (!readInt("  Sort by (0=id 1=name 2=altitude 3=period 4=inclination): ", 0, 4, key)) continue;
            if (!readInt("  Order (0=ascending 1=descending): ", 0, 1, dir)) continue;
            ds::DynArray<int> slots;
            Result r = cat.sortedSlots(static_cast<SortKey>(key), dir == 0, slots);
            if (!r.ok()) std::cout << "  " << r.message << "\n";
            else showList(slots, cat, 15);
        } else if (choice == 6) {
            double lo = 0, hi = 0;
            if (!readDouble("  Lower altitude (km): ", 0, 100000, lo)) continue;
            if (!readDouble("  Upper altitude (km): ", lo, 100000, hi)) continue;
            ds::DynArray<int> slots;
            cat.altitudeBand(lo, hi, slots);
            std::printf("  %zu object(s) occupy the band %.0f-%.0f km.\n", slots.size(), lo, hi);
            showList(slots, cat, 10);
        } else if (choice == 7) {
            double hrs = 0, thr = 0;
            if (cat.size() == 0) { std::cout << "  The catalogue is empty.\n"; continue; }
            if (!readDouble("  Window (hours, 0.1..72): ", 0.1, 72, hrs)) continue;
            if (!readDouble("  Report approaches closer than (km, 0.1..50): ", 0.1, 50, thr)) continue;
            ScreeningParams p;
            p.startUnixMin = nowUnixMin();
            p.windowMin = hrs * 60.0;
            p.thresholdKm = thr;
            ds::DynArray<Conjunction> out;
            ScreeningSession s(cat);
            s.begin(p);
            while (!s.advance(200)) {}
            s.finish(out);
            std::printf("  %zu conjunction(s). pre-filter kept %zu objects, %zu pair checks, %zu refinements.\n",
                        out.size(), s.objectsConsidered(), s.pairChecks(), s.refinements());
            for (size_t i = 0; i < out.size() && i < 10; ++i) {
                const Conjunction& c = out[i];
                std::printf("  %-6s Pc=%.2e miss=%7.3f km v=%5.2f km/s  %s x %s  at %s\n", riskLevelName(c.level), c.pc,
                            c.missKm, c.relSpeedKmS, cat.find(c.idA)->name.c_str(), cat.find(c.idB)->name.c_str(),
                            utc(c.tcaUnixMin).c_str());
            }
        } else if (choice == 8) {
            int a = 0, b = 0;
            double days = 0;
            if (!readInt("  Object 1 id: ", 1, 999999999, a)) continue;
            if (!readInt("  Object 2 id: ", 1, 999999999, b)) continue;
            if (!readDouble("  Window (days, 0.1..30): ", 0.1, 30, days)) continue;
            PairAnalysis r = analyzePair(cat, a, b, nowUnixMin(), days * 1440.0);
            if (!r.valid) { std::cout << "  " << r.error << "\n"; continue; }
            std::printf("  closest sampled distance %.3f km at %s\n  close approaches: %zu, max Pc %.2e, cumulative Pc %.2e\n",
                        r.minSeparationKm, utc(r.minSeparationAtUnixMin).c_str(), r.closeApproaches, r.maxPc, r.cumulativePc);
        } else if (choice == 9) {
            CatalogStats s = cat.stats();
            std::printf("  objects %zu | active %zu debris %zu rocket bodies %zu | constellation %zu\n", s.total, s.active,
                        s.debris, s.rocketBodies, s.constellation);
            std::printf("  LEO %zu  MEO %zu  GEO %zu  HEO %zu\n", s.byClass[0], s.byClass[1], s.byClass[2], s.byClass[3]);
            std::printf("  AVL tree: %zu nodes, height %d (a perfect tree would be %d), %ld rotations so far, valid=%s\n",
                        cat.altitudeIndex().size(), cat.altitudeIndex().height(),
                        static_cast<int>(std::ceil(std::log2(static_cast<double>(cat.altitudeIndex().size()) + 1))),
                        cat.altitudeIndex().rotationCount(), cat.altitudeIndex().validate() ? "yes" : "NO");
            std::printf("  Hash table: %zu entries, %zu buckets, load %.2f, %zu rehashes, longest chain %zu\n",
                        cat.idTable().size(), cat.idTable().bucketCount(), cat.idTable().loadFactor(),
                        cat.idTable().rehashCount(), cat.idTable().maxChainLength());
        } else if (choice == 10) {
            std::string path = readLine("  TLE file path: ");
            std::ifstream f(path.c_str());
            if (!f) { std::cout << "  Could not open that file.\n"; continue; }
            std::stringstream ss;
            ss << f.rdbuf();
            LoadReport r = loadTleText(cat, ss.str());
            std::printf("  added %zu, duplicates %zu, rejected %zu %s\n", r.added, r.duplicates, r.rejected,
                        r.firstError.empty() ? "" : ("(first error: " + r.firstError + ")").c_str());
        } else if (choice == 11) {
            int n = 0;
            if (!readInt("  How many demo objects (60..40000): ", 60, 40000, n)) continue;
            cat.clear();
            generateDemoCatalog(cat, n, 42, nowUnixMin());
            std::printf("  generated %zu synthetic objects.\n", cat.size());
        }
    }
    return 0;
}
