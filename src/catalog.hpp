// ============================================================================
//  catalog.hpp  --  The object catalogue: ties the three data structures
//  together.
//
//      objects_   DynArray<SpaceObject>      storage (slot = array index)
//      idIndex_   HashTable<int,int>         NORAD id  -> slot        O(1)
//      altIndex_  AltitudeAVL                altitude ranges -> id    O(log n)
//
//  Why two indexes?  Looking an object up by its id is a point query, which a
//  hash table answers in O(1).  Asking "what is flying between 780 and 820 km?"
//  is an ordered/range query, which a hash table cannot do but a balanced
//  search tree answers in O(log n + k).
//
//  Error handling: no exceptions (the same core is compiled to WebAssembly
//  without exception support).  Every mutating operation returns a Result
//  whose status tells the caller exactly what went wrong.
// ============================================================================
#pragma once
#include <string>

#include "avl_tree.hpp"
#include "dynarray.hpp"
#include "hash_table.hpp"
#include "orbit.hpp"

enum class Status : int { Ok = 0, EmptyCatalog, NotFound, DuplicateId, InvalidInput };

struct Result {
    Status status = Status::Ok;
    std::string message;
    bool ok() const { return status == Status::Ok; }
};

enum class SortKey : int { Id = 0, Name, Altitude, Period, Inclination };

struct CatalogStats {
    size_t total = 0;
    size_t active = 0, debris = 0, rocketBodies = 0, constellation = 0;
    size_t byClass[4] = {0, 0, 0, 0};  // LEO, MEO, GEO, HEO
};

class Catalog {
public:
    Catalog() : live_(0) {}

    // ---- CRUD -------------------------------------------------------------
    Result add(SpaceObject obj);                          // O(log n) + O(1)
    Result remove(int id);                                // O(log n)
    Result update(int id, const SpaceObject& replacement);  // O(log n)
    void clear();

    // ---- queries ----------------------------------------------------------
    const SpaceObject* find(int id) const;                // O(1) average
    int slotOf(int id) const;                             // -1 if absent
    size_t size() const { return live_; }
    size_t slotCount() const { return objects_.size(); }
    const SpaceObject& at(int slot) const { return objects_[slot]; }

    // id (exact) or case-insensitive name substring; at most `limit` hits.
    void search(const std::string& query, size_t limit, ds::DynArray<int>& slots) const;  // O(n)

    // Sorted list of live slots (manual QuickSort).  EmptyCatalog if none.
    Result sortedSlots(SortKey key, bool ascending, ds::DynArray<int>& out) const;  // O(n log n)

    // Objects whose altitude range overlaps [lo, hi] km (AVL interval query).
    void altitudeBand(double lo, double hi, ds::DynArray<int>& slots) const;  // O(log n + k)
    size_t countPerigeeBand(double lo, double hi) const { return altIndex_.countKeyRange(lo, hi); }

    template <class F>
    void forEachLive(F&& visit) const {
        for (size_t i = 0; i < objects_.size(); ++i)
            if (objects_[i].alive) visit(static_cast<int>(i), objects_[i]);
    }

    CatalogStats stats() const;

    // ---- internals exposed for statistics / tests -------------------------
    const ds::AltitudeAVL& altitudeIndex() const { return altIndex_; }
    const ds::HashTable<int, int>& idTable() const { return idIndex_; }

private:
    ds::DynArray<SpaceObject> objects_;
    ds::HashTable<int, int> idIndex_;
    ds::AltitudeAVL altIndex_;
    size_t live_;
};

// ---- helpers shared by the console app, tests and the WebAssembly API ------
std::string toUpper(const std::string& s);
bool looksLikeConstellation(const std::string& name);
ObjType guessTypeFromName(const std::string& name);

struct LoadReport {
    size_t added = 0;
    size_t rejected = 0;
    size_t duplicates = 0;
    std::string firstError;
};

// Parses TLE text (2-line or 3-line format) and adds the objects.
LoadReport loadTleText(Catalog& cat, const std::string& text);

// Deterministic synthetic catalogue (clearly NOT real data).
size_t generateDemoCatalog(Catalog& cat, int count, unsigned seed, double epochUnixMin);
