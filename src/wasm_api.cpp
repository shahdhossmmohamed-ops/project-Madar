// ============================================================================
//  wasm_api.cpp  --  The thin C interface between the C++ core and the browser.
//
//  Compiled to WebAssembly (clang --target=wasm32-wasi, no exceptions).  All
//  heavy work -- catalogue, AVL, hash table, heap, QuickSort, conjunction
//  screening -- happens in C++.  JavaScript only draws.  Complex results are
//  returned as JSON text that JavaScript reads from linear memory:
//        api_json_ptr() / api_json_len()
//  and the 3-D positions are written into a Float32 buffer read via
//        api_positions_ptr().
// ============================================================================
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "binary_heap.hpp"
#include "catalog.hpp"
#include "conjunction.hpp"
#include "sorting.hpp"

#define EXPORT extern "C" __attribute__((used, visibility("default")))

namespace {

Catalog g_cat;
ScreeningSession* g_session = nullptr;
std::string g_json;
ds::DynArray<float> g_pos;
ds::DynArray<unsigned char> g_flags;  // per live object: type | constellation<<2 | class<<3
ds::DynArray<int> g_posIds;
ds::DynArray<Conjunction> g_conj;
double g_screenStart = 0;

// ---- JSON helpers --------------------------------------------------------
void esc(const std::string& s, std::string& out) {
    out += '"';
    for (size_t i = 0; i < s.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (c == '"' || c == '\\') { out += '\\'; out += static_cast<char>(c); }
        else if (c < 0x20) out += ' ';
        else out += static_cast<char>(c);
    }
    out += '"';
}

void num(std::string& out, double v) {
    if (!std::isfinite(v)) { out += "null"; return; }
    char b[48];
    std::snprintf(b, sizeof b, "%.10g", v);
    out += b;
}

void key(std::string& out, const char* k, bool first = false) {
    if (!first) out += ',';
    out += '"';
    out += k;
    out += "\":";
}

void resultJson(const Result& r) {
    g_json = "{\"ok\":";
    g_json += r.ok() ? "true" : "false";
    g_json += ",\"status\":";
    num(g_json, static_cast<int>(r.status));
    g_json += ",\"message\":";
    esc(r.message, g_json);
    g_json += "}";
}

void objectJson(int slot, const SpaceObject& o, std::string& out) {
    out += "{";
    key(out, "slot", true); num(out, slot);
    key(out, "id"); num(out, o.id);
    key(out, "name"); esc(o.name, out);
    key(out, "type"); esc(objTypeName(o.type), out);
    key(out, "class"); esc(orbitClassName(o.orbitClass), out);
    key(out, "constellation"); out += o.constellation ? "true" : "false";
    key(out, "inc"); num(out, o.el.incDeg);
    key(out, "raan"); num(out, o.el.raanDeg);
    key(out, "ecc"); num(out, o.el.ecc);
    key(out, "argp"); num(out, o.el.argpDeg);
    key(out, "ma"); num(out, o.el.meanAnomDeg);
    key(out, "mm"); num(out, o.el.meanMotion);
    key(out, "radius"); num(out, o.radiusM);
    key(out, "perigee"); num(out, o.perigeeAlt);
    key(out, "apogee"); num(out, o.apogeeAlt);
    key(out, "period"); num(out, o.periodMin);
    out += "}";
}

void conjJson(const Conjunction& c, std::string& out) {
    const SpaceObject* A = g_cat.find(c.idA);
    const SpaceObject* B = g_cat.find(c.idB);
    out += "{";
    key(out, "idA", true); num(out, c.idA);
    key(out, "idB"); num(out, c.idB);
    key(out, "nameA"); esc(A ? A->name : "?", out);
    key(out, "nameB"); esc(B ? B->name : "?", out);
    key(out, "tca"); num(out, c.tcaUnixMin);
    key(out, "missKm"); num(out, c.missKm);
    key(out, "relSpeed"); num(out, c.relSpeedKmS);
    key(out, "sigma"); num(out, c.sigmaKm);
    key(out, "pc"); num(out, c.pc);
    key(out, "level"); esc(riskLevelName(c.level), out);
    out += "}";
}

SpaceObject objectFrom(int id, const char* name, int type, double inc, double raan, double ecc, double argp,
                       double ma, double mm, double radius, double epoch) {
    SpaceObject o;
    o.id = id;
    o.name = name ? name : "";
    o.type = static_cast<ObjType>(type < 0 ? 0 : (type > 2 ? 2 : type));
    o.constellation = looksLikeConstellation(o.name);
    o.radiusM = radius > 0 ? radius : defaultRadiusM(o.type);
    o.el.incDeg = inc;
    o.el.raanDeg = raan;
    o.el.ecc = ecc;
    o.el.argpDeg = argp;
    o.el.meanAnomDeg = ma;
    o.el.meanMotion = mm;
    o.el.epochUnixMin = epoch;
    return o;
}

// ---- Data-Structures Lab instances (small, separate from the catalogue) ----
ds::AltitudeAVL g_labAvl;
struct MaxFirst { bool operator()(int a, int b) const { return a > b; } };
ds::BinaryHeap<int, MaxFirst> g_labHeap;
ds::HashTable<int, int> g_labHash(8);
long g_labHashCollisionsLast = 0;

}  // namespace

// ============================================================================
//  memory helpers
// ============================================================================
EXPORT void* api_alloc(int n) { return std::malloc(static_cast<size_t>(n) + 1); }
EXPORT void api_free(void* p) { std::free(p); }
EXPORT const char* api_json_ptr() { return g_json.c_str(); }
EXPORT int api_json_len() { return static_cast<int>(g_json.size()); }

// ============================================================================
//  catalogue management
// ============================================================================
EXPORT int api_load_demo(int count, int seed, double epochUnixMin) {
    g_cat.clear();
    return static_cast<int>(generateDemoCatalog(g_cat, count, static_cast<unsigned>(seed), epochUnixMin));
}

EXPORT void api_clear() { g_cat.clear(); }
EXPORT int api_size() { return static_cast<int>(g_cat.size()); }

// replace = 1 clears the catalogue first
EXPORT void api_load_tle(const char* text, int replace) {
    if (replace) g_cat.clear();
    LoadReport r = loadTleText(g_cat, text);
    g_json = "{";
    key(g_json, "added", true); num(g_json, static_cast<double>(r.added));
    key(g_json, "rejected"); num(g_json, static_cast<double>(r.rejected));
    key(g_json, "duplicates"); num(g_json, static_cast<double>(r.duplicates));
    key(g_json, "firstError"); esc(r.firstError, g_json);
    key(g_json, "total"); num(g_json, static_cast<double>(g_cat.size()));
    g_json += "}";
}

EXPORT void api_add(int id, const char* name, int type, double inc, double raan, double ecc, double argp, double ma,
                    double mm, double radius, double epoch) {
    resultJson(g_cat.add(objectFrom(id, name, type, inc, raan, ecc, argp, ma, mm, radius, epoch)));
}

EXPORT void api_update(int id, const char* name, int type, double inc, double raan, double ecc, double argp, double ma,
                       double mm, double radius, double epoch) {
    resultJson(g_cat.update(id, objectFrom(id, name, type, inc, raan, ecc, argp, ma, mm, radius, epoch)));
}

EXPORT void api_remove(int id) { resultJson(g_cat.remove(id)); }

EXPORT void api_get(int id) {
    const SpaceObject* o = g_cat.find(id);
    g_json.clear();
    if (!o) { g_json = "null"; return; }
    objectJson(g_cat.slotOf(id), *o, g_json);
}

EXPORT void api_search(const char* query, int limit) {
    ds::DynArray<int> slots;
    g_cat.search(query, static_cast<size_t>(limit < 1 ? 1 : limit), slots);
    g_json = "[";
    for (size_t i = 0; i < slots.size(); ++i) {
        if (i) g_json += ',';
        objectJson(slots[i], g_cat.at(slots[i]), g_json);
    }
    g_json += "]";
}

// key: 0 id, 1 name, 2 altitude, 3 period, 4 inclination
EXPORT void api_sorted(int sortKey, int ascending, int offset, int limit) {
    ds::DynArray<int> slots;
    Result r = g_cat.sortedSlots(static_cast<SortKey>(sortKey), ascending != 0, slots);
    g_json = "{";
    key(g_json, "ok", true); g_json += r.ok() ? "true" : "false";
    key(g_json, "message"); esc(r.message, g_json);
    key(g_json, "total"); num(g_json, static_cast<double>(slots.size()));
    key(g_json, "items"); g_json += "[";
    size_t end = static_cast<size_t>(offset + limit);
    for (size_t i = static_cast<size_t>(offset < 0 ? 0 : offset); i < slots.size() && i < end; ++i) {
        if (i > static_cast<size_t>(offset)) g_json += ',';
        objectJson(slots[i], g_cat.at(slots[i]), g_json);
    }
    g_json += "]}";
}

EXPORT void api_altitude_band(double lo, double hi, int limit) {
    ds::DynArray<int> slots;
    g_cat.altitudeBand(lo, hi, slots);
    g_json = "{";
    key(g_json, "count", true); num(g_json, static_cast<double>(slots.size()));
    key(g_json, "items"); g_json += "[";
    for (size_t i = 0; i < slots.size() && static_cast<int>(i) < limit; ++i) {
        if (i) g_json += ',';
        objectJson(slots[i], g_cat.at(slots[i]), g_json);
    }
    g_json += "]}";
}

// ============================================================================
//  statistics panels
// ============================================================================
EXPORT void api_stats() {
    CatalogStats s = g_cat.stats();
    g_json = "{";
    key(g_json, "total", true); num(g_json, static_cast<double>(s.total));
    key(g_json, "active"); num(g_json, static_cast<double>(s.active));
    key(g_json, "debris"); num(g_json, static_cast<double>(s.debris));
    key(g_json, "rocketBodies"); num(g_json, static_cast<double>(s.rocketBodies));
    key(g_json, "constellation"); num(g_json, static_cast<double>(s.constellation));
    key(g_json, "leo"); num(g_json, static_cast<double>(s.byClass[0]));
    key(g_json, "meo"); num(g_json, static_cast<double>(s.byClass[1]));
    key(g_json, "geo"); num(g_json, static_cast<double>(s.byClass[2]));
    key(g_json, "heo"); num(g_json, static_cast<double>(s.byClass[3]));
    key(g_json, "avlHeight"); num(g_json, g_cat.altitudeIndex().height());
    key(g_json, "avlRotations"); num(g_json, static_cast<double>(g_cat.altitudeIndex().rotationCount()));
    key(g_json, "hashBuckets"); num(g_json, static_cast<double>(g_cat.idTable().bucketCount()));
    key(g_json, "hashRehashes"); num(g_json, static_cast<double>(g_cat.idTable().rehashCount()));
    key(g_json, "hashLoad"); num(g_json, g_cat.idTable().loadFactor());
    key(g_json, "hashMaxChain"); num(g_json, static_cast<double>(g_cat.idTable().maxChainLength()));
    g_json += "}";
}

// Which orbit class is most crowded?  Uses the AVL range counter on 100-km shells.
EXPORT void api_congestion(int cls) {
    struct Band { double lo, hi; };
    double lo = 200, hi = 2000, step = 100;
    if (cls == 1) { lo = 2000; hi = 35786; step = 3000; }
    if (cls == 2) { lo = 35000; hi = 36600; step = 200; }
    if (cls == 3) { lo = 2000; hi = 60000; step = 5000; }
    double bestN = -1, bestLo = lo, bestDensity = 0;
    size_t total = 0;
    for (double a = lo; a < hi; a += step) {
        size_t n = g_cat.countPerigeeBand(a, a + step);
        total += n;
        double r1 = orbit::kEarthRadius + a, r2 = orbit::kEarthRadius + a + step;
        double vol = 4.0 / 3.0 * orbit::kPi * (r2 * r2 * r2 - r1 * r1 * r1);
        if (static_cast<double>(n) > bestN) { bestN = static_cast<double>(n); bestLo = a; bestDensity = static_cast<double>(n) / vol; }
    }
    const char* level = "LOW";
    if (cls == 0) {
        double scale = bestDensity * 1e9;  // objects per 10^9 km^3
        level = scale > 200 ? "SEVERE" : scale > 80 ? "HIGH" : scale > 30 ? "MODERATE-HIGH" : scale > 10 ? "MODERATE" : "LOW";
    } else {
        level = bestN > 400 ? "HIGH" : bestN > 100 ? "MODERATE" : "LOW";
    }
    g_json = "{";
    key(g_json, "level", true); esc(level, g_json);
    key(g_json, "shellLo"); num(g_json, bestLo);
    key(g_json, "shellHi"); num(g_json, bestLo + step);
    key(g_json, "count"); num(g_json, bestN < 0 ? 0 : bestN);
    key(g_json, "density"); num(g_json, bestDensity);
    key(g_json, "totalInRange"); num(g_json, static_cast<double>(total));
    g_json += "}";
}

// Debris-source ranking: group debris by parent name in a HASH TABLE, then
// order the groups with our QuickSort.
EXPORT void api_debris_sources(int topN) {
    ds::HashTable<std::string, int> counts(64);
    g_cat.forEachLive([&](int, const SpaceObject& o) {
        if (o.type != ObjType::Debris) return;
        std::string n = o.name;
        if (n.size() > 4 && n.compare(n.size() - 4, 4, " DEB") == 0) n.resize(n.size() - 4);
        if (n.compare(0, 7, "UNKNOWN") == 0 || n.compare(0, 4, "TEST") == 0) return;
        int* c = counts.find(n);
        if (c) ++*c; else counts.insert(n, 1);
    });
    struct Group { std::string name; int n; };
    ds::DynArray<Group> groups;
    counts.forEach([&](const std::string& k, const int& v) { groups.push_back(Group{k, v}); });
    ds::quickSort(groups.data(), static_cast<int>(groups.size()), [](const Group& a, const Group& b) {
        return a.n != b.n ? a.n > b.n : a.name < b.name;
    });
    g_json = "{";
    key(g_json, "sources", true); num(g_json, static_cast<double>(groups.size()));
    key(g_json, "items"); g_json += "[";
    for (size_t i = 0; i < groups.size() && static_cast<int>(i) < topN; ++i) {
        if (i) g_json += ',';
        g_json += "{\"name\":"; esc(groups[i].name, g_json);
        g_json += ",\"fragments\":"; num(g_json, groups[i].n);
        g_json += "}";
    }
    g_json += "]}";
}

// Objects whose orbit is low enough to decay soon, ranked by estimated lifetime.
EXPORT void api_reentry(int limit) {
    struct Item { int slot; double hours; };
    ds::DynArray<Item> items;
    g_cat.forEachLive([&](int slot, const SpaceObject& o) {
        if (o.perigeeAlt > 380.0 || o.apogeeAlt > 700.0) return;
        items.push_back(Item{slot, estimateLifetimeHours(o.perigeeAlt + 0.33 * (o.apogeeAlt - o.perigeeAlt))});
    });
    ds::quickSort(items.data(), static_cast<int>(items.size()),
                  [](const Item& a, const Item& b) { return a.hours != b.hours ? a.hours < b.hours : a.slot < b.slot; });
    g_json = "{";
    key(g_json, "total", true); num(g_json, static_cast<double>(items.size()));
    key(g_json, "items"); g_json += "[";
    for (size_t i = 0; i < items.size() && static_cast<int>(i) < limit; ++i) {
        const SpaceObject& o = g_cat.at(items[i].slot);
        if (i) g_json += ',';
        g_json += "{\"id\":"; num(g_json, o.id);
        g_json += ",\"name\":"; esc(o.name, g_json);
        g_json += ",\"type\":"; esc(objTypeName(o.type), g_json);
        g_json += ",\"inc\":"; num(g_json, o.el.incDeg);
        g_json += ",\"alt\":"; num(g_json, o.perigeeAlt);
        g_json += ",\"hours\":"; num(g_json, items[i].hours);
        g_json += ",\"large\":"; g_json += (o.radiusM >= 2.0 && o.type != ObjType::Debris) ? "true" : "false";
        g_json += "}";
    }
    g_json += "]}";
}

// ============================================================================
//  positions for the 3-D view
// ============================================================================
// filter: 0 all, 1 active, 2 debris, 3 rocket bodies, 4 constellations
EXPORT int api_compute_positions(double unixMin, int filter) {
    g_pos.clear();
    g_flags.clear();
    g_posIds.clear();
    g_cat.forEachLive([&](int, const SpaceObject& o) {
        bool keep = filter == 0 || (filter == 1 && o.type == ObjType::ActiveSat) ||
                    (filter == 2 && o.type == ObjType::Debris) || (filter == 3 && o.type == ObjType::RocketBody) ||
                    (filter == 4 && o.constellation);
        if (!keep) return;
        orbit::StateVector s = propagate(o, unixMin);
        g_pos.push_back(static_cast<float>(s.r.x));
        g_pos.push_back(static_cast<float>(s.r.y));
        g_pos.push_back(static_cast<float>(s.r.z));
        g_flags.push_back(static_cast<unsigned char>(static_cast<int>(o.type) | (o.constellation ? 4 : 0) |
                                                     (static_cast<int>(o.orbitClass) << 3)));
        g_posIds.push_back(o.id);
    });
    return static_cast<int>(g_flags.size());
}
EXPORT const float* api_positions_ptr() { return g_pos.data(); }
EXPORT const unsigned char* api_flags_ptr() { return g_flags.data(); }
EXPORT const int* api_ids_ptr() { return g_posIds.data(); }

// Orbit path of one object (n points over one revolution) into the position buffer.
EXPORT int api_orbit_path(int id, double unixMin, int n) {
    g_pos.clear();
    const SpaceObject* o = g_cat.find(id);
    if (!o || n < 8) return 0;
    for (int i = 0; i <= n; ++i) {
        orbit::StateVector s = propagate(*o, unixMin + o->periodMin * i / n);
        g_pos.push_back(static_cast<float>(s.r.x));
        g_pos.push_back(static_cast<float>(s.r.y));
        g_pos.push_back(static_cast<float>(s.r.z));
    }
    return n + 1;
}

EXPORT void api_state(int id, double unixMin) {
    const SpaceObject* o = g_cat.find(id);
    g_json = "null";
    if (!o) return;
    orbit::StateVector s = propagate(*o, unixMin);
    double r = orbit::norm(s.r);
    g_json = "{";
    key(g_json, "x", true); num(g_json, s.r.x);
    key(g_json, "y"); num(g_json, s.r.y);
    key(g_json, "z"); num(g_json, s.r.z);
    key(g_json, "alt"); num(g_json, r - orbit::kEarthRadius);
    key(g_json, "speed"); num(g_json, orbit::norm(s.v));
    g_json += "}";
}

// ============================================================================
//  conjunction screening
// ============================================================================
EXPORT int api_screen_begin(double startUnixMin, double windowMin, double stepSec, double thresholdKm) {
    delete g_session;
    g_session = new ScreeningSession(g_cat);
    ScreeningParams p;
    p.startUnixMin = startUnixMin;
    p.windowMin = windowMin;
    p.stepSec = stepSec;
    p.thresholdKm = thresholdKm;
    g_screenStart = startUnixMin;
    return static_cast<int>(g_session->begin(p));
}

// returns 1 when finished
EXPORT int api_screen_advance(int steps) { return g_session && g_session->advance(steps) ? 1 : 0; }
EXPORT double api_screen_progress() { return g_session ? g_session->progress() : 1.0; }

EXPORT void api_screen_finish(int limit) {
    g_conj.clear();
    if (g_session) g_session->finish(g_conj);
    g_json = "{";
    key(g_json, "total", true); num(g_json, static_cast<double>(g_conj.size()));
    if (g_session) {
        key(g_json, "considered"); num(g_json, static_cast<double>(g_session->objectsConsidered()));
        key(g_json, "pruned"); num(g_json, static_cast<double>(g_session->prunedByAltitude()));
        key(g_json, "pairChecks"); num(g_json, static_cast<double>(g_session->pairChecks()));
        key(g_json, "refinements"); num(g_json, static_cast<double>(g_session->refinements()));
        key(g_json, "gridCells"); num(g_json, static_cast<double>(g_session->gridTable().size()));
        key(g_json, "gridBuckets"); num(g_json, static_cast<double>(g_session->gridTable().bucketCount()));
        key(g_json, "gridRehashes"); num(g_json, static_cast<double>(g_session->gridTable().rehashCount()));
    }
    key(g_json, "items"); g_json += "[";
    for (size_t i = 0; i < g_conj.size() && static_cast<int>(i) < limit; ++i) {
        if (i) g_json += ',';
        conjJson(g_conj[i], g_json);
    }
    g_json += "]}";
}

EXPORT void api_pair(int idA, int idB, double startUnixMin, double windowMin) {
    PairAnalysis r = analyzePair(g_cat, idA, idB, startUnixMin, windowMin);
    g_json = "{";
    key(g_json, "valid", true); g_json += r.valid ? "true" : "false";
    key(g_json, "error"); esc(r.error, g_json);
    if (r.valid) {
        const SpaceObject* A = g_cat.find(idA);
        const SpaceObject* B = g_cat.find(idB);
        key(g_json, "nameA"); esc(A->name, g_json);
        key(g_json, "nameB"); esc(B->name, g_json);
        key(g_json, "minSeparation"); num(g_json, r.minSeparationKm);
        key(g_json, "minSeparationAt"); num(g_json, r.minSeparationAtUnixMin);
        key(g_json, "closeApproaches"); num(g_json, static_cast<double>(r.closeApproaches));
        key(g_json, "maxPc"); num(g_json, r.maxPc);
        key(g_json, "cumulativePc"); num(g_json, r.cumulativePc);
        key(g_json, "events"); g_json += "[";
        for (size_t i = 0; i < r.events.size(); ++i) {
            if (i) g_json += ',';
            conjJson(r.events[i], g_json);
        }
        g_json += "]";
    }
    g_json += "}";
}

// ============================================================================
//  Data-Structures Lab  (small instances the user can poke at)
// ============================================================================
EXPORT void api_lab_avl_reset() { g_labAvl.clear(); g_json = "{}"; }

static void labAvlJson(bool changed, const char* msg) {
    g_json = "{";
    key(g_json, "changed", true); g_json += changed ? "true" : "false";
    key(g_json, "message"); esc(msg, g_json);
    key(g_json, "size"); num(g_json, static_cast<double>(g_labAvl.size()));
    key(g_json, "height"); num(g_json, g_labAvl.height());
    key(g_json, "rotations"); num(g_json, static_cast<double>(g_labAvl.rotationCount()));
    key(g_json, "last"); g_json += "[";
    for (size_t i = 0; i < g_labAvl.lastRotations().size(); ++i) {
        if (i) g_json += ',';
        g_json += "{\"kind\":\"";
        g_json += g_labAvl.lastRotations()[i].kind;
        g_json += "\",\"pivot\":";
        num(g_json, g_labAvl.lastRotations()[i].pivotId);
        g_json += "}";
    }
    g_json += "]";
    key(g_json, "tree"); g_labAvl.toJson(g_json);
    g_json += "}";
}

EXPORT void api_lab_avl_insert(int k) {
    bool ok = g_labAvl.insert(ds::AltEntry{static_cast<double>(k), static_cast<double>(k), k});
    labAvlJson(ok, ok ? "Inserted." : "Key already exists - nothing changed.");
}

EXPORT void api_lab_avl_remove(int k) {
    if (g_labAvl.empty()) { labAvlJson(false, "The tree is empty - nothing to delete."); return; }
    bool ok = g_labAvl.remove(static_cast<double>(k), k);
    labAvlJson(ok, ok ? "Deleted." : "Key not found.");
}

EXPORT void api_lab_heap_reset() { g_labHeap.clear(); g_json = "{}"; }

static void labHeapJson(const char* msg, bool ok, int popped, bool hasPopped) {
    g_json = "{";
    key(g_json, "ok", true); g_json += ok ? "true" : "false";
    key(g_json, "message"); esc(msg, g_json);
    if (hasPopped) { key(g_json, "popped"); num(g_json, popped); }
    key(g_json, "swaps"); num(g_json, static_cast<double>(g_labHeap.swapCount()));
    key(g_json, "items"); g_json += "[";
    for (size_t i = 0; i < g_labHeap.size(); ++i) {
        if (i) g_json += ',';
        num(g_json, g_labHeap.at(i));
    }
    g_json += "]";
    key(g_json, "last"); g_json += "[";
    for (size_t i = 0; i < g_labHeap.lastSwaps().size(); ++i) {
        if (i) g_json += ',';
        g_json += "[";
        num(g_json, g_labHeap.lastSwaps()[i].a);
        g_json += ",";
        num(g_json, g_labHeap.lastSwaps()[i].b);
        g_json += "]";
    }
    g_json += "]}";
}

EXPORT void api_lab_heap_push(int v) {
    g_labHeap.push(v);
    labHeapJson("Pushed and sifted up.", true, 0, false);
}

EXPORT void api_lab_heap_pop() {
    int v = 0;
    bool ok = g_labHeap.pop(v);
    labHeapJson(ok ? "Popped the maximum and sifted down." : "The queue is empty - nothing to pop.", ok, v, ok);
}

EXPORT void api_lab_hash_reset() { g_labHash.clear(); g_json = "{}"; }

static void labHashJson(const char* msg, bool ok) {
    g_json = "{";
    key(g_json, "ok", true); g_json += ok ? "true" : "false";
    key(g_json, "message"); esc(msg, g_json);
    key(g_json, "size"); num(g_json, static_cast<double>(g_labHash.size()));
    key(g_json, "buckets"); num(g_json, static_cast<double>(g_labHash.bucketCount()));
    key(g_json, "rehashes"); num(g_json, static_cast<double>(g_labHash.rehashCount()));
    key(g_json, "load"); num(g_json, g_labHash.loadFactor());
    key(g_json, "table"); g_json += "[";
    for (size_t b = 0; b < g_labHash.bucketCount(); ++b) {
        if (b) g_json += ',';
        g_json += "[";
        bool first = true;
        g_labHash.forEachInBucket(b, [&](const int& k, const int&) {
            if (!first) g_json += ',';
            first = false;
            num(g_json, k);
        });
        g_json += "]";
    }
    g_json += "]}";
}

EXPORT void api_lab_hash_insert(int k) {
    size_t before = g_labHash.rehashCount();
    bool ok = g_labHash.insert(k, k);
    labHashJson(!ok ? "Key already exists." : (g_labHash.rehashCount() > before ? "Inserted - load factor passed 0.75, the table REHASHED (buckets doubled)." : "Inserted."), ok);
}

EXPORT void api_lab_hash_erase(int k) {
    if (g_labHash.empty()) { labHashJson("The table is empty - nothing to delete.", false); return; }
    bool ok = g_labHash.erase(k);
    labHashJson(ok ? "Deleted." : "Key not found.", ok);
}

EXPORT void api_lab_hash_find(int k) {
    const int* v = static_cast<const ds::HashTable<int, int>&>(g_labHash).find(k);
    char buf[96];
    std::snprintf(buf, sizeof buf, v ? "Found in bucket %zu." : "Not found (it would live in bucket %zu).", g_labHash.bucketOf(k));
    labHashJson(buf, v != nullptr);
}

namespace {
struct LabSortObserver {
    ds::DynArray<int> frames;  // flattened: lo, hi, pivotIndex, then n values
    int n = 0;
    template <typename T>
    void onPartition(const T* a, int lo, int hi, int p) {
        frames.push_back(lo);
        frames.push_back(hi);
        frames.push_back(p);
        for (int i = 0; i < n; ++i) frames.push_back(a[i]);
    }
};
}  // namespace

// Sorts the given numbers with the project's QuickSort (cutoff 3 so every
// partition is visible) and returns the array after every partition step.
EXPORT void api_lab_sort(const int* values, int n) {
    g_json.clear();
    if (n < 1) { g_json = "{\"ok\":false,\"message\":\"Nothing to sort.\"}"; return; }
    if (n > 40) n = 40;
    ds::DynArray<int> a;
    for (int i = 0; i < n; ++i) a.push_back(values[i]);
    LabSortObserver obs;
    obs.n = n;
    ds::quickSort(a.data(), n, [](int x, int y) { return x < y; }, &obs, 3);
    g_json = "{\"ok\":true,\"n\":";
    num(g_json, n);
    g_json += ",\"frames\":[";
    size_t stride = static_cast<size_t>(n) + 3;
    for (size_t f = 0; f * stride < obs.frames.size(); ++f) {
        if (f) g_json += ',';
        g_json += "{\"lo\":"; num(g_json, obs.frames[f * stride]);
        g_json += ",\"hi\":"; num(g_json, obs.frames[f * stride + 1]);
        g_json += ",\"p\":"; num(g_json, obs.frames[f * stride + 2]);
        g_json += ",\"a\":[";
        for (int i = 0; i < n; ++i) {
            if (i) g_json += ',';
            num(g_json, obs.frames[f * stride + 3 + i]);
        }
        g_json += "]}";
    }
    g_json += "],\"result\":[";
    for (int i = 0; i < n; ++i) {
        if (i) g_json += ',';
        num(g_json, a[i]);
    }
    g_json += "]}";
}

// Catalogue AVL tree top levels (depth-limited) for the Lab's "real data" view.
EXPORT void api_catalog_avl_json() {
    g_json.clear();
    g_cat.altitudeIndex().toJson(g_json);
}

// ============================================================================
//  Micro-benchmarks for the Lab page: the SAME question answered with the
//  smart structure (hash table / AVL tree) and with a plain linear scan.
//  Timing is done by JavaScript (performance.now); these return a checksum so
//  the compiler cannot optimise the work away.
// ============================================================================
EXPORT double api_bench_hash(int reps) {
    double sum = 0;
    size_t n = g_cat.slotCount();
    if (n == 0) return 0;
    for (int r = 0; r < reps; ++r) {
        int id = g_cat.at(static_cast<int>((static_cast<unsigned>(r) * 2654435761u) % n)).id;
        const SpaceObject* o = g_cat.find(id);
        if (o) sum += o->perigeeAlt;
    }
    return sum;
}

EXPORT double api_bench_linear(int reps) {
    double sum = 0;
    size_t n = g_cat.slotCount();
    if (n == 0) return 0;
    for (int r = 0; r < reps; ++r) {
        int id = g_cat.at(static_cast<int>((static_cast<unsigned>(r) * 2654435761u) % n)).id;
        for (size_t i = 0; i < n; ++i)
            if (g_cat.at(static_cast<int>(i)).alive && g_cat.at(static_cast<int>(i)).id == id) {
                sum += g_cat.at(static_cast<int>(i)).perigeeAlt;
                break;
            }
    }
    return sum;
}

EXPORT double api_bench_band_avl(int reps, double lo, double hi) {
    double sum = 0;
    for (int r = 0; r < reps; ++r) sum += static_cast<double>(g_cat.altitudeIndex().countOverlap(lo, hi));
    return sum;
}

EXPORT double api_bench_band_linear(int reps, double lo, double hi) {
    double sum = 0;
    for (int r = 0; r < reps; ++r) {
        size_t c = 0;
        for (size_t i = 0; i < g_cat.slotCount(); ++i) {
            const SpaceObject& o = g_cat.at(static_cast<int>(i));
            if (o.alive && o.perigeeAlt <= hi && o.apogeeAlt >= lo) ++c;
        }
        sum += static_cast<double>(c);
    }
    return sum;
}

// Whole catalogue as CSV (for export).
EXPORT void api_export_csv() {
    g_json = "id,name,type,class,inclination_deg,raan_deg,eccentricity,arg_perigee_deg,mean_anomaly_deg,mean_motion_rev_day,perigee_km,apogee_km,period_min\n";
    char b[320];
    g_cat.forEachLive([&](int, const SpaceObject& o) {
        std::string nm = o.name;
        for (size_t i = 0; i < nm.size(); ++i) if (nm[i] == ',' || nm[i] == '"') nm[i] = ' ';
        std::snprintf(b, sizeof b, "%d,%s,%s,%s,%.5f,%.5f,%.7f,%.5f,%.5f,%.8f,%.2f,%.2f,%.3f\n", o.id, nm.c_str(),
                      objTypeName(o.type), orbitClassName(o.orbitClass), o.el.incDeg, o.el.raanDeg, o.el.ecc,
                      o.el.argpDeg, o.el.meanAnomDeg, o.el.meanMotion, o.perigeeAlt, o.apogeeAlt, o.periodMin);
        g_json += b;
    });
}
