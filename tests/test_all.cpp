// ============================================================================
//  test_all.cpp  --  Unit tests for every data structure and the engine.
//  Build & run:   make test
//  A tiny hand-made harness is used so there is nothing to install.
// ============================================================================
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "../src/avl_tree.hpp"
#include "../src/binary_heap.hpp"
#include "../src/catalog.hpp"
#include "../src/conjunction.hpp"
#include "../src/dynarray.hpp"
#include "../src/hash_table.hpp"
#include "../src/sorting.hpp"

static int g_checks = 0, g_failed = 0;
#define CHECK(cond)                                                                \
    do {                                                                           \
        ++g_checks;                                                                \
        if (!(cond)) {                                                             \
            ++g_failed;                                                            \
            std::printf("    FAILED  %s   (%s:%d)\n", #cond, __FILE__, __LINE__);  \
        }                                                                          \
    } while (0)

static void section(const char* name) { std::printf("[ %s ]\n", name); }

static unsigned long long g_rng = 123456789ULL;
static unsigned rnd() {
    g_rng = g_rng * 6364136223846793005ULL + 1442695040888963407ULL;
    return static_cast<unsigned>(g_rng >> 33);
}

// ---------------------------------------------------------------- DynArray --
static void testDynArray() {
    section("DynArray");
    ds::DynArray<int> a;
    CHECK(a.empty());
    for (int i = 0; i < 1000; ++i) a.push_back(i);
    CHECK(a.size() == 1000);
    CHECK(a[0] == 0 && a[999] == 999);
    a.pop_back();
    CHECK(a.size() == 999 && a.back() == 998);
    ds::DynArray<int> b = a;  // deep copy
    b[0] = 42;
    CHECK(a[0] == 0 && b[0] == 42);
    ds::DynArray<std::string> s;
    for (int i = 0; i < 100; ++i) s.push_back("item" + std::to_string(i));
    CHECK(s[57] == "item57");
    a.clear();
    CHECK(a.empty());
}

// --------------------------------------------------------------------- AVL --
static void testAvl() {
    section("AVL tree (altitude index)");
    ds::AltitudeAVL t;
    CHECK(t.empty() && t.height() == 0 && t.validate());
    CHECK(!t.remove(100, 1));  // delete from an empty tree must be safe

    // ascending inserts are the worst case for an unbalanced BST
    for (int i = 1; i <= 1023; ++i) CHECK(t.insert({100.0 + i, 110.0 + i, i}));
    CHECK(t.size() == 1023);
    CHECK(t.validate());
    CHECK(t.height() <= 14);  // 1.44*log2(1025) ~= 14.4, perfectly balanced would be 10
    CHECK(t.rotationCount() > 0);

    CHECK(!t.insert({101.0, 111.0, 1}));  // duplicate key refused
    CHECK(t.size() == 1023);
    CHECK(t.contains(500.0, 400));
    CHECK(!t.contains(500.0, 401));

    // ordered traversal really is sorted
    double prev = -1;
    bool sorted = true;
    size_t seen = 0;
    t.inorder([&](const ds::AltEntry& e) {
        if (e.low < prev) sorted = false;
        prev = e.low;
        ++seen;
    });
    CHECK(sorted && seen == 1023);

    // range queries agree with brute force
    CHECK(t.countKeyRange(200, 300) == 100);
    size_t brute = 0;
    t.inorder([&](const ds::AltEntry& e) { if (e.high >= 400 && e.low <= 450) ++brute; });
    CHECK(t.countOverlap(400, 450) == brute);

    // deletions keep the tree balanced (leaf, one child, two children, root)
    for (int i = 1; i <= 1023; i += 2) CHECK(t.remove(100.0 + i, i));
    CHECK(t.size() == 511);
    CHECK(t.validate());
    CHECK(!t.remove(100.0 + 1, 1));  // already gone
    for (int i = 2; i <= 1022; i += 2) CHECK(t.remove(100.0 + i, i));
    CHECK(t.empty() && t.validate());

    // random operations against a reference list
    ds::AltitudeAVL r;
    std::vector<std::pair<double, int> > ref;
    for (int step = 0; step < 4000; ++step) {
        int id = static_cast<int>(rnd() % 600);
        double low = static_cast<double>(rnd() % 50) * 10.0;
        if (rnd() % 3) {
            bool exists = false;
            for (size_t k = 0; k < ref.size(); ++k) if (ref[k].first == low && ref[k].second == id) exists = true;
            bool ins = r.insert({low, low + 5, id});
            CHECK(ins == !exists);
            if (ins) ref.push_back(std::make_pair(low, id));
        } else if (!ref.empty()) {
            size_t k = rnd() % ref.size();
            CHECK(r.remove(ref[k].first, ref[k].second));
            ref.erase(ref.begin() + k);
        }
    }
    CHECK(r.size() == ref.size());
    CHECK(r.validate());
}

// ------------------------------------------------------------------- Hash --
static void testHash() {
    section("Hash table (separate chaining + rehashing)");
    ds::HashTable<int, int> h(8);
    CHECK(h.empty());
    CHECK(h.find(5) == nullptr);
    CHECK(!h.erase(5));  // erase from empty table is safe
    size_t startBuckets = h.bucketCount();
    for (int i = 0; i < 5000; ++i) CHECK(h.insert(i * 7, i));
    CHECK(h.size() == 5000);
    CHECK(h.bucketCount() > startBuckets);  // it rehashed
    CHECK(h.rehashCount() >= 9);
    CHECK(h.loadFactor() <= 0.75 + 1e-9);
    for (int i = 0; i < 5000; ++i) {
        int* v = h.find(i * 7);
        CHECK(v && *v == i);
    }
    CHECK(!h.insert(7, 99));  // duplicate refused, value unchanged
    CHECK(*h.find(7) == 1);
    h.put(7, 99);
    CHECK(*h.find(7) == 99);
    for (int i = 0; i < 5000; i += 2) CHECK(h.erase(i * 7));
    CHECK(h.size() == 2500);
    CHECK(h.find(0) == nullptr && h.find(7) != nullptr);
    CHECK(h.maxChainLength() < 12);  // the hash spreads keys well
    h.clear();
    CHECK(h.empty() && h.find(7) == nullptr);
    CHECK(h.insert(1, 1));  // reusable after clear (free list)

    ds::HashTable<std::string, int> names;
    names.insert("ISS", 25544);
    names.insert("HUBBLE", 20580);
    CHECK(*names.find("ISS") == 25544);
    CHECK(names.find("NOPE") == nullptr);
}

// -------------------------------------------------------------------- Heap --
struct MaxFirst { bool operator()(int a, int b) const { return a > b; } };
static void testHeap() {
    section("Binary heap (priority queue)");
    ds::BinaryHeap<int, MaxFirst> h;
    int out = 0;
    CHECK(h.empty() && h.top() == nullptr);
    CHECK(!h.pop(out));  // pop from empty heap reports failure, no crash
    std::vector<int> ref;
    for (int i = 0; i < 2000; ++i) {
        int v = static_cast<int>(rnd() % 100000);
        h.push(v);
        ref.push_back(v);
        CHECK(h.isValidHeap());
    }
    CHECK(h.size() == 2000);
    int prev = 1 << 30;
    bool ordered = true;
    while (h.pop(out)) {
        if (out > prev) ordered = false;
        prev = out;
    }
    CHECK(ordered && h.empty());

    ds::BinaryHeap<int, MaxFirst> one;
    one.push(7);
    CHECK(*one.top() == 7);
    one.push(7);
    one.push(7);
    CHECK(one.size() == 3 && one.isValidHeap());  // duplicates are fine
}

// --------------------------------------------------------------- QuickSort --
struct Less { bool operator()(int a, int b) const { return a < b; } };
static bool isSorted(const std::vector<int>& v) {
    for (size_t i = 1; i < v.size(); ++i) if (v[i - 1] > v[i]) return false;
    return true;
}
static void testSort() {
    section("QuickSort");
    std::vector<int> v;
    ds::quickSort(v.data(), 0, Less());  // empty input
    std::vector<int> one(1, 5);
    ds::quickSort(one.data(), 1, Less());
    CHECK(one[0] == 5);

    for (int size : {2, 3, 4, 13, 100, 5000}) {
        std::vector<int> random(size), asc(size), desc(size), same(size, 4), few(size);
        for (int i = 0; i < size; ++i) {
            random[i] = static_cast<int>(rnd() % 1000);
            asc[i] = i;
            desc[i] = size - i;
            few[i] = static_cast<int>(rnd() % 3);
        }
        ds::quickSort(random.data(), size, Less());
        ds::quickSort(asc.data(), size, Less());
        ds::quickSort(desc.data(), size, Less());
        ds::quickSort(same.data(), size, Less());
        ds::quickSort(few.data(), size, Less());
        CHECK(isSorted(random) && isSorted(asc) && isSorted(desc) && isSorted(same) && isSorted(few));
    }
    std::vector<int> big(200000);
    for (size_t i = 0; i < big.size(); ++i) big[i] = static_cast<int>(i);  // already sorted: no stack overflow
    ds::quickSort(big.data(), static_cast<int>(big.size()), Less());
    CHECK(isSorted(big));
}

// ------------------------------------------------------------------- Orbit --
static SpaceObject makeObj(int id, const char* name, double inc, double raan, double ecc, double argp, double ma,
                           double altKm, ObjType t = ObjType::ActiveSat) {
    SpaceObject o;
    o.id = id;
    o.name = name;
    o.type = t;
    o.radiusM = defaultRadiusM(t);
    o.el.incDeg = inc;
    o.el.raanDeg = raan;
    o.el.ecc = ecc;
    o.el.argpDeg = argp;
    o.el.meanAnomDeg = ma;
    double a = orbit::kEarthRadius + altKm;
    o.el.meanMotion = std::sqrt(orbit::kMu / (a * a * a)) * 86400.0 / orbit::kTwoPi;
    return o;
}

static void testOrbit() {
    section("Orbit model");
    SpaceObject o = makeObj(1, "T", 51.6, 10, 0.0, 0, 0, 400);
    CHECK(validateObject(o).empty());
    deriveParameters(o);
    CHECK(std::fabs(o.perigeeAlt - 400.0) < 0.5);
    CHECK(std::fabs(o.periodMin - 92.6) < 0.5);
    CHECK(o.orbitClass == OrbitClass::LEO);
    orbit::StateVector s = propagate(o, 0);
    CHECK(std::fabs(orbit::norm(s.r) - (orbit::kEarthRadius + 400)) < 1.0);
    CHECK(std::fabs(orbit::norm(s.v) - 7.67) < 0.05);  // circular speed at 400 km
    // energy/radius stay constant over a day for a circular orbit
    bool steady = true;
    for (int k = 0; k < 100; ++k) {
        double r = orbit::norm(propagate(o, k * 14.4).r);
        if (std::fabs(r - (orbit::kEarthRadius + 400)) > 1.0) steady = false;
    }
    CHECK(steady);

    SpaceObject geo = makeObj(2, "GEO", 0.1, 0, 0.0001, 0, 0, 35786);
    CHECK(validateObject(geo).empty());
    deriveParameters(geo);
    CHECK(geo.orbitClass == OrbitClass::GEO);

    // validation of bad input
    SpaceObject bad = o;
    bad.el.ecc = 1.5;
    CHECK(!validateObject(bad).empty());
    bad = o;
    bad.el.incDeg = -5;
    CHECK(!validateObject(bad).empty());
    bad = makeObj(3, "LOW", 51, 0, 0, 0, 0, 20);
    CHECK(!validateObject(bad).empty());  // below 80 km
    bad = o;
    bad.name = "";
    CHECK(!validateObject(bad).empty());
    bad = o;
    bad.id = 0;
    CHECK(!validateObject(bad).empty());
    CHECK(daysFromCivil(1970, 1, 1) == 0);
    CHECK(daysFromCivil(2000, 3, 1) == 11017);
}

// ----------------------------------------------------------------- Catalog --
static void testCatalog() {
    section("Catalog (hash table + AVL + sort)");
    Catalog c;
    ds::DynArray<int> slots;
    Result r = c.remove(1);
    CHECK(r.status == Status::EmptyCatalog);
    r = c.sortedSlots(SortKey::Id, true, slots);
    CHECK(r.status == Status::EmptyCatalog);
    c.search("ISS", 10, slots);
    CHECK(slots.empty());

    CHECK(c.add(makeObj(25544, "ISS (ZARYA)", 51.6, 0, 0.0005, 0, 0, 420)).ok());
    CHECK(c.add(makeObj(20580, "HST", 28.5, 0, 0.0003, 0, 0, 540)).ok());
    CHECK(c.add(makeObj(43013, "NOAA 20", 98.7, 0, 0.0001, 0, 0, 825)).ok());
    CHECK(c.size() == 3);
    CHECK(c.add(makeObj(25544, "DUPLICATE", 51.6, 0, 0, 0, 0, 420)).status == Status::DuplicateId);
    CHECK(c.add(makeObj(5, "BAD", 51.6, 0, 2.0, 0, 0, 420)).status == Status::InvalidInput);
    CHECK(c.size() == 3);

    CHECK(c.find(20580) && c.find(20580)->name == "HST");
    CHECK(c.find(999) == nullptr);
    c.search("iss", 10, slots);
    CHECK(slots.size() == 1 && c.at(slots[0]).id == 25544);
    c.search("43013", 10, slots);
    CHECK(slots.size() == 1 && c.at(slots[0]).name == "NOAA 20");
    c.search("zzz", 10, slots);
    CHECK(slots.empty());

    CHECK(c.sortedSlots(SortKey::Altitude, false, slots).ok());
    CHECK(c.at(slots[0]).id == 43013 && c.at(slots[2]).id == 25544);
    CHECK(c.sortedSlots(SortKey::Name, true, slots).ok());
    CHECK(c.at(slots[0]).name == "HST");

    c.altitudeBand(400, 600, slots);
    CHECK(slots.size() == 2);  // ISS and HST
    c.altitudeBand(900, 1000, slots);
    CHECK(slots.empty());

    // update that changes the altitude must re-index the AVL tree
    SpaceObject moved = *c.find(20580);
    moved = makeObj(20580, "HST", 28.5, 0, 0.0003, 0, 0, 900);
    CHECK(c.update(20580, moved).ok());
    c.altitudeBand(880, 920, slots);
    CHECK(slots.size() == 1);
    CHECK(c.altitudeIndex().validate());
    CHECK(c.update(777, moved).status == Status::NotFound);

    CHECK(c.remove(25544).ok());
    CHECK(c.find(25544) == nullptr && c.size() == 2);
    CHECK(c.remove(25544).status == Status::NotFound);
    CHECK(c.altitudeIndex().size() == 2);
    CHECK(c.sortedSlots(SortKey::Id, true, slots).ok() && slots.size() == 2);  // dead slot skipped

    // TLE loader (real ISS-style element set)
    Catalog t;
    const char* tle =
        "ISS (ZARYA)\n"
        "1 25544U 98067A   24001.50000000  .00016717  00000-0  10270-3 0  9994\n"
        "2 25544  51.6416 247.4627 0006703 130.5360 325.0288 15.50000000 12345\n"
        "BAD LINE\n"
        "1 99999U 98067A   24001.50000000  .00016717  00000-0  10270-3 0  9994\n"
        "2 99999  51.6416 247.4627 9999999 130.5360 325.0288 15.50000000 12345\n";
    LoadReport lr = loadTleText(t, tle);
    CHECK(lr.added == 1 && lr.rejected == 1);
    CHECK(t.find(25544) && std::fabs(t.find(25544)->el.incDeg - 51.6416) < 1e-6);
    CHECK(std::fabs(t.find(25544)->el.ecc - 0.0006703) < 1e-9);

    // demo catalogue is deterministic and valid
    Catalog d1, d2;
    generateDemoCatalog(d1, 1500, 5, 0);
    generateDemoCatalog(d2, 1500, 5, 0);
    CHECK(d1.size() == 1500 && d2.size() == 1500);
    CHECK(d1.at(100).el.raanDeg == d2.at(100).el.raanDeg);
    CHECK(d1.altitudeIndex().validate());
    CHECK(d1.altitudeIndex().size() == d1.size());
    CatalogStats st = d1.stats();
    CHECK(st.byClass[0] + st.byClass[1] + st.byClass[2] + st.byClass[3] == 1500);
}

// ------------------------------------------------------------- Conjunction --
static void testConjunction() {
    section("Conjunction engine");
    CHECK(collisionProbability(0, 0.5, 0.005) > collisionProbability(2, 0.5, 0.005));
    CHECK(collisionProbability(0, 0, 0.005) == 0);
    CHECK(classifyRisk(1e-3) == RiskLevel::Critical);
    CHECK(classifyRisk(2e-5) == RiskLevel::High);
    CHECK(classifyRisk(1e-6) == RiskLevel::Medium);
    CHECK(classifyRisk(1e-12) == RiskLevel::Low);
    CHECK(estimateLifetimeHours(200) < estimateLifetimeHours(400));
    CHECK(estimateLifetimeHours(1000) > 1e6);

    Catalog empty;
    ds::DynArray<Conjunction> out;
    CHECK(screenConjunctions(empty, ScreeningParams(), out) == 0);  // empty catalogue is safe

    // Two satellites on the same circular orbit, 90 degrees apart: never close.
    Catalog far;
    far.add(makeObj(1, "A", 53, 0, 0, 0, 0, 550));
    far.add(makeObj(2, "B", 53, 0, 0, 0, 90, 550));
    ScreeningParams p;
    p.windowMin = 300;
    p.thresholdKm = 5;
    CHECK(screenConjunctions(far, p, out) == 0);

    // Two satellites in crossing planes, phased to arrive at the crossing point together.
    // Orbit A: i=0 (equatorial). Orbit B: i=90 crossing the equator at RAAN=0.
    // Both are at the crossing (x = +r) at t=0 when M = 0 for both.
    Catalog hit;
    hit.add(makeObj(10, "CHASER", 0.0, 0, 0, 0, 0, 700));
    hit.add(makeObj(11, "TARGET", 90.0, 0, 0, 0, 0.004, 700.2));  // tiny phase offset
    p.windowMin = 20;
    p.thresholdKm = 20;
    size_t n = screenConjunctions(hit, p, out);
    CHECK(n == 1);
    if (n == 1) {
        CHECK(out[0].missKm < 5.0);
        CHECK(out[0].relSpeedKmS > 9.0 && out[0].relSpeedKmS < 12.0);  // crossing orbits at ~7.5 km/s each
        CHECK(out[0].pc > 0);
    }

    // heap ordering of results: highest Pc first
    Catalog d;
    generateDemoCatalog(d, 800, 3, 0);
    ScreeningParams q;
    q.startUnixMin = 0;
    q.windowMin = 360;
    q.thresholdKm = 3;
    screenConjunctions(d, q, out);
    bool ordered = true;
    for (size_t i = 1; i < out.size(); ++i) if (out[i].pc > out[i - 1].pc) ordered = false;
    CHECK(ordered);

    // pair analysis
    PairAnalysis pa = analyzePair(hit, 10, 11, 0, 60);
    CHECK(pa.valid && pa.closeApproaches >= 1);
    CHECK(!analyzePair(hit, 10, 10, 0, 60).valid);
    CHECK(!analyzePair(hit, 10, 404, 0, 60).valid);
    CHECK(!analyzePair(empty, 1, 2, 0, 60).valid);
    CHECK(!analyzePair(hit, 10, 11, 0, -5).valid);
}

int main() {
    std::printf("Running unit tests...\n");
    testDynArray();
    testAvl();
    testHash();
    testHeap();
    testSort();
    testOrbit();
    testCatalog();
    testConjunction();
    std::printf("\n%d checks, %d failed\n", g_checks, g_failed);
    return g_failed == 0 ? 0 : 1;
}
