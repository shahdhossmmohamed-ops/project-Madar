#include "catalog.hpp"

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>

#include "sorting.hpp"

using ds::AltEntry;
using ds::DynArray;

// ---------------------------------------------------------------------------
//  helpers
// ---------------------------------------------------------------------------
std::string toUpper(const std::string& s) {
    std::string r = s;
    for (size_t i = 0; i < r.size(); ++i) r[i] = static_cast<char>(std::toupper(static_cast<unsigned char>(r[i])));
    return r;
}

bool looksLikeConstellation(const std::string& name) {
    static const char* prefixes[] = {"STARLINK", "ONEWEB", "IRIDIUM", "GLOBALSTAR", "ORBCOMM", "DEMOSTAR", "DEMONET"};
    std::string u = toUpper(name);
    for (size_t i = 0; i < sizeof(prefixes) / sizeof(prefixes[0]); ++i)
        if (u.compare(0, std::strlen(prefixes[i]), prefixes[i]) == 0) return true;
    return false;
}

ObjType guessTypeFromName(const std::string& name) {
    std::string u = toUpper(name);
    if (u.find(" DEB") != std::string::npos) return ObjType::Debris;
    if (u.find("R/B") != std::string::npos || u.find(" RB") != std::string::npos) return ObjType::RocketBody;
    return ObjType::ActiveSat;
}

static Result makeResult(Status s, const std::string& msg) {
    Result r;
    r.status = s;
    r.message = msg;
    return r;
}

// ---------------------------------------------------------------------------
//  CRUD
// ---------------------------------------------------------------------------
Result Catalog::add(SpaceObject obj) {
    std::string err = validateObject(obj);
    if (!err.empty()) return makeResult(Status::InvalidInput, err);
    if (idIndex_.contains(obj.id))
        return makeResult(Status::DuplicateId, "An object with id " + std::to_string(obj.id) + " already exists.");

    deriveParameters(obj);
    obj.alive = true;
    int slot = static_cast<int>(objects_.size());
    objects_.push_back(obj);
    idIndex_.insert(obj.id, slot);
    altIndex_.insert(AltEntry{obj.perigeeAlt, obj.apogeeAlt, obj.id});
    ++live_;
    return makeResult(Status::Ok, "Object added.");
}

Result Catalog::remove(int id) {
    if (live_ == 0) return makeResult(Status::EmptyCatalog, "The catalogue is empty; nothing to delete.");
    int* slot = idIndex_.find(id);
    if (!slot) return makeResult(Status::NotFound, "No object with id " + std::to_string(id) + ".");
    SpaceObject& o = objects_[*slot];
    altIndex_.remove(o.perigeeAlt, o.id);
    o.alive = false;
    idIndex_.erase(id);
    --live_;
    return makeResult(Status::Ok, "Object deleted.");
}

Result Catalog::update(int id, const SpaceObject& replacement) {
    if (live_ == 0) return makeResult(Status::EmptyCatalog, "The catalogue is empty; nothing to edit.");
    int* slotPtr = idIndex_.find(id);
    if (!slotPtr) return makeResult(Status::NotFound, "No object with id " + std::to_string(id) + ".");

    SpaceObject next = replacement;
    next.id = id;  // the id is the key and never changes
    std::string err = validateObject(next);
    if (!err.empty()) return makeResult(Status::InvalidInput, err);

    deriveParameters(next);
    next.alive = true;
    SpaceObject& cur = objects_[*slotPtr];
    altIndex_.remove(cur.perigeeAlt, cur.id);   // the altitude key may change
    cur = next;
    altIndex_.insert(AltEntry{cur.perigeeAlt, cur.apogeeAlt, cur.id});
    return makeResult(Status::Ok, "Object updated.");
}

void Catalog::clear() {
    objects_.clear();
    idIndex_.clear();
    altIndex_.clear();
    live_ = 0;
}

// ---------------------------------------------------------------------------
//  queries
// ---------------------------------------------------------------------------
const SpaceObject* Catalog::find(int id) const {
    const int* slot = idIndex_.find(id);
    return slot ? &objects_[*slot] : nullptr;
}

int Catalog::slotOf(int id) const {
    const int* slot = idIndex_.find(id);
    return slot ? *slot : -1;
}

void Catalog::search(const std::string& query, size_t limit, DynArray<int>& slots) const {
    slots.clear();
    if (live_ == 0 || query.empty()) return;

    // 1. exact id (O(1) through the hash table)
    bool digits = true;
    for (size_t i = 0; i < query.size(); ++i)
        if (!std::isdigit(static_cast<unsigned char>(query[i]))) digits = false;
    if (digits && query.size() <= 9) {
        int slot = slotOf(std::atoi(query.c_str()));
        if (slot >= 0) slots.push_back(slot);
    }

    // 2. case-insensitive name substring (linear scan, O(n))
    std::string q = toUpper(query);
    for (size_t i = 0; i < objects_.size() && slots.size() < limit; ++i) {
        const SpaceObject& o = objects_[i];
        if (!o.alive) continue;
        if (slots.size() > 0 && static_cast<int>(i) == slots[0]) continue;  // already added by id
        if (toUpper(o.name).find(q) != std::string::npos) slots.push_back(static_cast<int>(i));
    }
}

Result Catalog::sortedSlots(SortKey key, bool ascending, DynArray<int>& out) const {
    out.clear();
    if (live_ == 0) return makeResult(Status::EmptyCatalog, "The catalogue is empty.");
    for (size_t i = 0; i < objects_.size(); ++i)
        if (objects_[i].alive) out.push_back(static_cast<int>(i));

    const DynArray<SpaceObject>& objs = objects_;
    auto before = [&objs, key, ascending](int a, int b) {
        const SpaceObject& x = objs[a];
        const SpaceObject& y = objs[b];
        double kx = 0, ky = 0;
        int cmp = 0;
        switch (key) {
            case SortKey::Id: kx = x.id; ky = y.id; break;
            case SortKey::Name: cmp = x.name.compare(y.name); break;
            case SortKey::Altitude: kx = x.perigeeAlt; ky = y.perigeeAlt; break;
            case SortKey::Period: kx = x.periodMin; ky = y.periodMin; break;
            case SortKey::Inclination: kx = x.el.incDeg; ky = y.el.incDeg; break;
        }
        if (key != SortKey::Name) cmp = (kx < ky) ? -1 : (kx > ky ? 1 : 0);
        if (cmp == 0) cmp = (x.id < y.id) ? -1 : (x.id > y.id ? 1 : 0);  // deterministic tie-break
        return ascending ? cmp < 0 : cmp > 0;
    };
    ds::quickSort(out.data(), static_cast<int>(out.size()), before);
    return makeResult(Status::Ok, "Sorted.");
}

void Catalog::altitudeBand(double lo, double hi, DynArray<int>& slots) const {
    slots.clear();
    altIndex_.queryOverlap(lo, hi, [&](const AltEntry& e) {
        int s = slotOf(e.id);
        if (s >= 0) slots.push_back(s);
    });
}

CatalogStats Catalog::stats() const {
    CatalogStats s;
    forEachLive([&](int, const SpaceObject& o) {
        ++s.total;
        if (o.type == ObjType::ActiveSat) ++s.active;
        else if (o.type == ObjType::Debris) ++s.debris;
        else ++s.rocketBodies;
        if (o.constellation) ++s.constellation;
        ++s.byClass[static_cast<int>(o.orbitClass)];
    });
    return s;
}

// ---------------------------------------------------------------------------
//  TLE parsing  (fixed-column format, see https://celestrak.org/NORAD/documentation/tle-fmt.php)
// ---------------------------------------------------------------------------
static std::string trim(const std::string& s) {
    size_t b = 0, e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

static bool field(const std::string& line, size_t from, size_t len, double& out) {
    if (line.size() < from + len) return false;
    std::string t = trim(line.substr(from, len));
    if (t.empty()) return false;
    char* end = nullptr;
    out = std::strtod(t.c_str(), &end);
    return end && *end == '\0';
}

static bool parseTle(const std::string& name, const std::string& l1, const std::string& l2,
                     SpaceObject& out, std::string& err) {
    if (l1.size() < 32 || l2.size() < 63) { err = "TLE line too short."; return false; }
    double id = 0, yy = 0, doy = 0, inc = 0, raan = 0, eccRaw = 0, argp = 0, ma = 0, mm = 0;
    if (!field(l1, 2, 5, id)) { err = "Bad catalogue number."; return false; }
    if (!field(l1, 18, 2, yy) || !field(l1, 20, 12, doy)) { err = "Bad epoch."; return false; }
    if (!field(l2, 8, 8, inc) || !field(l2, 17, 8, raan) || !field(l2, 26, 7, eccRaw) ||
        !field(l2, 34, 8, argp) || !field(l2, 43, 8, ma) || !field(l2, 52, 11, mm)) {
        err = "Bad orbital element field.";
        return false;
    }
    int year = static_cast<int>(yy) < 57 ? 2000 + static_cast<int>(yy) : 1900 + static_cast<int>(yy);
    out = SpaceObject();
    out.id = static_cast<int>(id);
    out.name = trim(name);
    if (out.name.empty()) out.name = "OBJECT " + std::to_string(out.id);
    out.type = guessTypeFromName(out.name);
    out.constellation = looksLikeConstellation(out.name);
    out.radiusM = defaultRadiusM(out.type);
    out.el.incDeg = inc;
    out.el.raanDeg = raan;
    out.el.ecc = eccRaw / 1e7;  // decimal point is implied
    out.el.argpDeg = argp;
    out.el.meanAnomDeg = ma;
    out.el.meanMotion = mm;
    out.el.epochUnixMin = (static_cast<double>(daysFromCivil(year, 1, 1)) + (doy - 1.0)) * 1440.0;
    return true;
}

LoadReport loadTleText(Catalog& cat, const std::string& text) {
    LoadReport rep;
    // split into lines (our own loop: no streams needed)
    DynArray<std::string> lines;
    std::string cur;
    for (size_t i = 0; i <= text.size(); ++i) {
        if (i == text.size() || text[i] == '\n') {
            if (!cur.empty() && cur.back() == '\r') cur.pop_back();
            if (!trim(cur).empty()) lines.push_back(cur);
            cur.clear();
        } else {
            cur.push_back(text[i]);
        }
    }
    for (size_t i = 0; i < lines.size(); ++i) {
        if (lines[i].size() > 1 && lines[i][0] == '1' && lines[i][1] == ' ' && i + 1 < lines.size() &&
            lines[i + 1].size() > 1 && lines[i + 1][0] == '2') {
            std::string name = (i > 0 && !(lines[i - 1][0] == '2' && lines[i - 1][1] == ' ')) ? lines[i - 1] : "";
            SpaceObject o;
            std::string err;
            if (parseTle(name, lines[i], lines[i + 1], o, err)) {
                Result r = cat.add(o);
                if (r.ok()) ++rep.added;
                else if (r.status == Status::DuplicateId) ++rep.duplicates;
                else {
                    ++rep.rejected;
                    if (rep.firstError.empty()) rep.firstError = r.message;
                }
            } else {
                ++rep.rejected;
                if (rep.firstError.empty()) rep.firstError = err;
            }
            ++i;  // skip line 2
        }
    }
    return rep;
}
