#include "conjunction.hpp"

#include <cmath>

#include "binary_heap.hpp"

using namespace orbit;
using ds::DynArray;

const char* riskLevelName(RiskLevel l) {
    switch (l) {
        case RiskLevel::Low: return "LOW";
        case RiskLevel::Medium: return "MEDIUM";
        case RiskLevel::High: return "HIGH";
        case RiskLevel::Critical: return "CRITICAL";
    }
    return "?";
}

double collisionProbability(double missKm, double sigmaKm, double radiusSumKm) {
    if (sigmaKm <= 0) return 0;
    double s2 = sigmaKm * sigmaKm;
    double pc = (radiusSumKm * radiusSumKm / (2.0 * s2)) * std::exp(-(missKm * missKm) / (2.0 * s2));
    return pc > 1.0 ? 1.0 : pc;
}

RiskLevel classifyRisk(double pc) {
    if (pc >= 1e-4) return RiskLevel::Critical;
    if (pc >= 1e-5) return RiskLevel::High;
    if (pc >= 1e-7) return RiskLevel::Medium;
    return RiskLevel::Low;
}

double positionSigmaKm(const SpaceObject& o, double tcaUnixMin) {
    double ageDays = std::fabs(tcaUnixMin - o.el.epochUnixMin) / 1440.0;
    return 0.5 + 1.0 * ageDays;
}

static void scoreConjunction(const SpaceObject& A, const SpaceObject& B, Conjunction& c) {
    double sa = positionSigmaKm(A, c.tcaUnixMin), sb = positionSigmaKm(B, c.tcaUnixMin);
    c.sigmaKm = std::sqrt(sa * sa + sb * sb);
    c.pc = collisionProbability(c.missKm, c.sigmaKm, (A.radiusM + B.radiusM) / 1000.0);
    c.level = classifyRisk(c.pc);
}

static double distanceAt(const SpaceObject& A, const SpaceObject& B, double t) {
    return norm(propagate(A, t).r - propagate(B, t).r);
}

// Golden-section search for the minimum of the distance on [lo, hi].
static double refineMinimum(const SpaceObject& A, const SpaceObject& B, double lo, double hi, double& tOut) {
    const double gr = 0.6180339887498949;
    double c = hi - gr * (hi - lo), d = lo + gr * (hi - lo);
    double fc = distanceAt(A, B, c), fd = distanceAt(A, B, d);
    for (int it = 0; it < 40; ++it) {
        if (fc < fd) {
            hi = d; d = c; fd = fc;
            c = hi - gr * (hi - lo);
            fc = distanceAt(A, B, c);
        } else {
            lo = c; c = d; fc = fd;
            d = lo + gr * (hi - lo);
            fd = distanceAt(A, B, d);
        }
    }
    tOut = 0.5 * (lo + hi);
    return distanceAt(A, B, tOut);
}

// ---------------------------------------------------------------------------
//  ScreeningSession
// ---------------------------------------------------------------------------
void ScreeningSession::reset() {
    sweepSlots_.clear();
    state_.clear();
    next_.clear();
    grid_.clear();
    pairIndex_.clear();
    found_.clear();
    stepIndex_ = 0;
    totalSteps_ = 0;
    pruned_ = pairChecks_ = refinements_ = 0;
}

size_t ScreeningSession::begin(const ScreeningParams& p) {
    reset();
    params_ = p;
    if (params_.stepSec < 5) params_.stepSec = 5;
    if (params_.thresholdKm < 0.1) params_.thresholdKm = 0.1;
    stepMin_ = params_.stepSec / 60.0;
    totalSteps_ = static_cast<long long>(std::ceil(params_.windowMin / stepMin_));
    double lim = 1.1 * (params_.thresholdKm + 0.5 * 20.0 * params_.stepSec) + 5.0;
    cellKm_ = lim + 1.0;

    // Step 1 -- altitude pre-filter with the AVL interval query.
    const ds::AltitudeAVL& avl = cat_.altitudeIndex();
    double thr = params_.thresholdKm;
    cat_.forEachLive([&](int slot, const SpaceObject& o) {
        size_t partners = 0;
        avl.queryOverlap(o.perigeeAlt - thr, o.apogeeAlt + thr, [&](const ds::AltEntry&) { ++partners; });
        if (partners > 1)  // more than just the object itself
            sweepSlots_.push_back(slot);
        else
            ++pruned_;
    });
    for (size_t i = 0; i < sweepSlots_.size(); ++i) {
        state_.push_back(StateVector{{0, 0, 0}, {0, 0, 0}});
        next_.push_back(-1);
    }
    return sweepSlots_.size();
}

static long long cellKey(const Vec3& r, double cell) {
    const long long off = 1 << 20;
    long long ix = static_cast<long long>(std::floor(r.x / cell)) + off;
    long long iy = static_cast<long long>(std::floor(r.y / cell)) + off;
    long long iz = static_cast<long long>(std::floor(r.z / cell)) + off;
    return (ix << 42) | (iy << 21) | iz;
}

static long long cellKeyFromIdx(long long ix, long long iy, long long iz) {
    return (ix << 42) | (iy << 21) | iz;
}

bool ScreeningSession::advance(int maxSteps) {
    const size_t m = sweepSlots_.size();
    const long long off = 1 << 20;
    int processed = 0;
    while (processed < maxSteps && stepIndex_ <= totalSteps_) {
        double t = params_.startUnixMin + static_cast<double>(stepIndex_) * stepMin_;

        // (a) propagate everything and drop each object into the hash grid
        grid_.clear();
        for (size_t i = 0; i < m; ++i) {
            state_[i] = propagate(cat_.at(sweepSlots_[i]), t);
            next_[i] = -1;
            long long key = cellKey(state_[i].r, cellKm_);
            int* head = grid_.find(key);
            if (head) {
                next_[i] = *head;
                *head = static_cast<int>(i);
            } else {
                grid_.insert(key, static_cast<int>(i));
            }
        }

        // (b) compare each object with objects in its own cell and in 13 "forward"
        //     neighbour cells (each unordered pair of cells is visited exactly once)
        static const int fwd[13][3] = {{0, 0, 1},  {0, 1, -1}, {0, 1, 0},  {0, 1, 1},  {1, -1, -1},
                                       {1, -1, 0}, {1, -1, 1}, {1, 0, -1}, {1, 0, 0},  {1, 0, 1},
                                       {1, 1, -1}, {1, 1, 0},  {1, 1, 1}};
        for (size_t i = 0; i < m; ++i) {
            const StateVector& si = state_[i];
            long long cx = static_cast<long long>(std::floor(si.r.x / cellKm_)) + off;
            long long cy = static_cast<long long>(std::floor(si.r.y / cellKm_)) + off;
            long long cz = static_cast<long long>(std::floor(si.r.z / cellKm_)) + off;
            for (int k = 0; k < 14; ++k) {
                int j;
                if (k == 0) {
                    j = next_[i];  // objects inserted earlier into the same cell
                } else {
                    const int* head = grid_.find(cellKeyFromIdx(cx + fwd[k - 1][0], cy + fwd[k - 1][1], cz + fwd[k - 1][2]));
                    if (!head) continue;
                    j = *head;
                }
                for (; j >= 0; j = next_[j]) {
                    ++pairChecks_;
                    const StateVector& sj = state_[j];
                    double d = norm(si.r - sj.r);
                    double vrel = norm(si.v - sj.v);
                    double lim = 1.1 * (params_.thresholdKm + 0.5 * vrel * params_.stepSec) + 5.0;
                    if (d > lim) continue;
                    // Linear estimate of the time of closest approach (seconds from now).
                    // Only pairs that reach their closest point inside this step's window
                    // are refined; pairs that are merely drifting apart are skipped.
                    Vec3 dr = si.r - sj.r, dv = si.v - sj.v;
                    double vv = dv.x * dv.x + dv.y * dv.y + dv.z * dv.z;
                    if (vv < 1e-8) continue;  // co-moving objects: distance never changes
                    double drdv = dr.x * dv.x + dr.y * dv.y + dr.z * dv.z;
                    double tStar = -drdv / vv;
                    if (std::fabs(tStar) > params_.stepSec) continue;
                    // Linear miss distance, with a margin for orbital curvature
                    // (relative acceleration is below ~0.02 km/s^2).
                    double missSq = dr.x * dr.x + dr.y * dr.y + dr.z * dr.z - drdv * drdv / vv;
                    double allow = params_.thresholdKm + 0.01 * params_.stepSec * params_.stepSec + 1.0;
                    if (missSq > allow * allow) continue;
                    refinePair(static_cast<int>(i), j, t);
                }
            }
        }
        ++stepIndex_;
        ++processed;
    }
    return stepIndex_ > totalSteps_;
}

void ScreeningSession::refinePair(int ia, int ib, double tStep) {
    ++refinements_;
    const SpaceObject& A = cat_.at(sweepSlots_[ia]);
    const SpaceObject& B = cat_.at(sweepSlots_[ib]);
    double tca = 0;
    double miss = refineMinimum(A, B, tStep - stepMin_, tStep + stepMin_, tca);
    // accept only if the minimum lies in this step's own half-interval, so
    // the same event is not reported twice by neighbouring steps
    if (std::fabs(tca - tStep) > stepMin_ * 0.5 + 1e-9) return;
    if (miss > params_.thresholdKm) return;

    Conjunction c;
    c.idA = A.id < B.id ? A.id : B.id;
    c.idB = A.id < B.id ? B.id : A.id;
    c.tcaUnixMin = tca;
    c.missKm = miss;
    c.relSpeedKmS = norm(propagate(A, tca).v - propagate(B, tca).v);
    scoreConjunction(A, B, c);

    long long key = (static_cast<long long>(c.idA) << 32) | static_cast<long long>(c.idB);
    int* idx = pairIndex_.find(key);
    if (idx) {
        if (c.missKm < found_[*idx].missKm) found_[*idx] = c;  // keep the closest event per pair
    } else {
        pairIndex_.insert(key, static_cast<int>(found_.size()));
        found_.push_back(c);
    }
}

namespace {
struct ByRisk {  // true when a must be served BEFORE b
    bool operator()(const Conjunction& a, const Conjunction& b) const {
        if (a.pc != b.pc) return a.pc > b.pc;
        return a.missKm < b.missKm;
    }
};
}  // namespace

void ScreeningSession::finish(DynArray<Conjunction>& out) {
    out.clear();
    ds::BinaryHeap<Conjunction, ByRisk> heap;
    for (size_t i = 0; i < found_.size(); ++i) heap.push(found_[i]);
    Conjunction c;
    while (heap.pop(c)) out.push_back(c);
}

size_t screenConjunctions(const Catalog& cat, const ScreeningParams& p, DynArray<Conjunction>& out) {
    ScreeningSession s(cat);
    s.begin(p);
    while (!s.advance(500)) {}
    s.finish(out);
    return out.size();
}

// ---------------------------------------------------------------------------
//  Two-object analysis
// ---------------------------------------------------------------------------
PairAnalysis analyzePair(const Catalog& cat, int idA, int idB, double startUnixMin, double windowMin) {
    PairAnalysis r;
    if (cat.size() == 0) { r.error = "The catalogue is empty."; return r; }
    if (idA == idB) { r.error = "Please choose two different objects."; return r; }
    const SpaceObject* A = cat.find(idA);
    const SpaceObject* B = cat.find(idB);
    if (!A) { r.error = "Object 1 was not found in the catalogue."; return r; }
    if (!B) { r.error = "Object 2 was not found in the catalogue."; return r; }
    if (!(windowMin > 0) || windowMin > 30.0 * 1440.0) { r.error = "The time window must be between 0 and 30 days."; return r; }

    const double stepMin = 10.0 / 60.0;
    size_t K = static_cast<size_t>(std::ceil(windowMin / stepMin));
    DynArray<double> d;
    d.reserve(K + 1);
    for (size_t k = 0; k <= K; ++k) d.push_back(distanceAt(*A, *B, startUnixMin + k * stepMin));

    r.valid = true;
    r.minSeparationKm = d[0];
    r.minSeparationAtUnixMin = startUnixMin;
    for (size_t k = 1; k <= K; ++k)
        if (d[k] < r.minSeparationKm) {
            r.minSeparationKm = d[k];
            r.minSeparationAtUnixMin = startUnixMin + k * stepMin;
        }

    double survive = 1.0;
    for (size_t k = 1; k < K; ++k) {
        if (!(d[k] <= d[k - 1] && d[k] < d[k + 1]) || d[k] > 1000.0) continue;
        double tca = 0;
        double miss = refineMinimum(*A, *B, startUnixMin + (k - 1) * stepMin, startUnixMin + (k + 1) * stepMin, tca);
        Conjunction c;
        c.idA = idA;
        c.idB = idB;
        c.tcaUnixMin = tca;
        c.missKm = miss;
        c.relSpeedKmS = norm(propagate(*A, tca).v - propagate(*B, tca).v);
        scoreConjunction(*A, *B, c);
        ++r.closeApproaches;
        if (c.pc > r.maxPc) r.maxPc = c.pc;
        survive *= (1.0 - c.pc);
        if (r.events.size() < 50) r.events.push_back(c);
    }
    r.cumulativePc = 1.0 - survive;
    return r;
}

double estimateLifetimeHours(double altKm) {
    // (altitude km, remaining life in hours) -- order-of-magnitude values for a
    // typical object at moderate solar activity.  Interpolated log-linearly.
    static const double alt[] = {150, 200, 250, 300, 350, 400, 500, 600};
    static const double hrs[] = {3, 36, 192, 1080, 5280, 26400, 216000, 2.0e6};
    const int n = 8;
    if (altKm <= alt[0]) return hrs[0];
    if (altKm >= alt[n - 1]) return 1e9;
    for (int i = 0; i + 1 < n; ++i) {
        if (altKm <= alt[i + 1]) {
            double f = (altKm - alt[i]) / (alt[i + 1] - alt[i]);
            return std::exp(std::log(hrs[i]) + f * (std::log(hrs[i + 1]) - std::log(hrs[i])));
        }
    }
    return 1e9;
}
