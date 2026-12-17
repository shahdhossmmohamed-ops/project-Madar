// ============================================================================
//  conjunction.hpp  --  Collision-risk engine.
//
//  Screening pipeline ("is anything going to pass close to anything else?"):
//
//   1. PRUNE with the altitude AVL tree.  Two objects can only come within
//      `threshold` km if their [perigee, apogee] ranges, widened by the
//      threshold, overlap.  Objects with no possible partner are dropped.
//      (interval query: O(log n + k) per object)
//   2. SWEEP time in small steps.  At every step each remaining object is
//      propagated and dropped into a 3-D grid stored in our HASH TABLE
//      (cell coordinates -> chain of objects).  Only objects in the same or
//      neighbouring cells are compared, so a step costs about O(n) instead of
//      O(n^2).  The hash table is cleared and rebuilt every step.
//   3. REFINE each close pair with a golden-section search for the exact time
//      and distance of closest approach (TCA).
//   4. SCORE: estimate the collision probability Pc.
//   5. RANK with a max-HEAP (priority queue): highest Pc first.
//
//  Probability model (illustrative, NOT operational): isotropic Gaussian
//  position error, combined sigma = sqrt(sA^2 + sB^2) with
//  s = 0.5 km + 1.0 km/day * |age of the element set at TCA|, and the small
//  hard-body approximation  Pc = (R^2 / (2 sigma^2)) * exp(-d^2 / (2 sigma^2)),
//  where R = rA + rB and d = miss distance.
// ============================================================================
#pragma once
#include "catalog.hpp"
#include "dynarray.hpp"
#include "hash_table.hpp"

enum class RiskLevel : int { Low = 0, Medium = 1, High = 2, Critical = 3 };
const char* riskLevelName(RiskLevel l);

struct Conjunction {
    int idA = 0, idB = 0;
    double tcaUnixMin = 0;    // time of closest approach
    double missKm = 0;        // distance at TCA
    double relSpeedKmS = 0;   // relative speed at TCA
    double sigmaKm = 0;       // combined position uncertainty used for Pc
    double pc = 0;            // collision probability estimate
    RiskLevel level = RiskLevel::Low;
};

double collisionProbability(double missKm, double sigmaKm, double radiusSumKm);
RiskLevel classifyRisk(double pc);
double positionSigmaKm(const SpaceObject& o, double tcaUnixMin);

struct ScreeningParams {
    double startUnixMin = 0;
    double windowMin = 1440;   // look-ahead window
    double stepSec = 30;       // sweep step
    double thresholdKm = 10;   // report approaches closer than this
};

// Incremental screening so a browser can show progress without freezing.
class ScreeningSession {
public:
    explicit ScreeningSession(const Catalog& cat) : cat_(cat), grid_(1024), pairIndex_(256) { reset(); }

    // Returns the number of objects kept after the altitude pre-filter.
    size_t begin(const ScreeningParams& p);
    // Process up to maxSteps time steps; returns true when the sweep is done.
    bool advance(int maxSteps);
    double progress() const { return totalSteps_ == 0 ? 1.0 : static_cast<double>(stepIndex_) / totalSteps_; }
    bool done() const { return stepIndex_ > totalSteps_; }

    // Drains the priority queue into `out` (highest risk first).
    void finish(ds::DynArray<Conjunction>& out);

    size_t objectsConsidered() const { return sweepSlots_.size(); }
    size_t prunedByAltitude() const { return pruned_; }
    size_t pairChecks() const { return pairChecks_; }
    size_t refinements() const { return refinements_; }
    const ds::HashTable<long long, int>& gridTable() const { return grid_; }

private:
    void reset();
    void refinePair(int ia, int ib, double tStep);

    const Catalog& cat_;
    ScreeningParams params_;
    ds::DynArray<int> sweepSlots_;
    ds::DynArray<orbit::StateVector> state_;
    ds::DynArray<int> next_;
    ds::HashTable<long long, int> grid_;        // cell key -> first object index in the cell
    ds::HashTable<long long, int> pairIndex_;   // pair key -> index into found_
    ds::DynArray<Conjunction> found_;
    double cellKm_ = 400, stepMin_ = 0.5;
    long long stepIndex_ = 0, totalSteps_ = 0;
    size_t pruned_ = 0, pairChecks_ = 0, refinements_ = 0;
};

// Convenience wrapper: run the whole screening in one call.
size_t screenConjunctions(const Catalog& cat, const ScreeningParams& p, ds::DynArray<Conjunction>& out);

// ---- two-object analysis (the "Collision Probability" form) ----------------
struct PairAnalysis {
    bool valid = false;
    std::string error;
    double minSeparationKm = 0;     // smallest sampled distance in the window
    double minSeparationAtUnixMin = 0;
    size_t closeApproaches = 0;     // local minima below 1000 km
    double maxPc = 0;
    double cumulativePc = 0;        // 1 - prod(1 - Pc_i)
    ds::DynArray<Conjunction> events;  // refined approaches, in time order (max 50)
};

PairAnalysis analyzePair(const Catalog& cat, int idA, int idB, double startUnixMin, double windowMin);

// Rough remaining orbital lifetime (hours) from altitude alone.  A heuristic
// for the re-entry watch, NOT a drag-model prediction.  Returns a large
// number for orbits that will not decay on a human time scale.
double estimateLifetimeHours(double altitudeKm);
