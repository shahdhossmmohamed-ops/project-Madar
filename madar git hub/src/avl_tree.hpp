// ============================================================================
//  avl_tree.hpp  --  Self-balancing AVL tree indexed by ORBITAL ALTITUDE.
//
//  Every tracked object owns one entry:
//        low  = perigee altitude (km)   <- primary BST key
//        high = apogee  altitude (km)
//        id   = catalogue id            <- tie-breaker, makes every key unique
//
//  The tree is *augmented*: each node also stores `maxHigh`, the largest apogee
//  found in its subtree.  This lets us answer "which objects occupy an altitude
//  band that overlaps [lo, hi]?" without scanning the whole catalogue (an
//  interval-tree query).  It is the basis of the conjunction pre-filter: two
//  objects can only ever come within d km of each other if their altitude
//  ranges, widened by d, overlap.
//
//  Complexity (n = number of objects, k = number of reported results):
//      insert / remove / contains     O(log n)   (height <= 1.44 log2(n+2))
//      queryOverlap / queryKeyRange   O(log n + k)
//      height / size                  O(1) / O(1)
//  Space: O(n) nodes, O(log n) recursion depth.
// ============================================================================
#pragma once
#include <cstdio>
#include <string>

#include "dynarray.hpp"

namespace ds {

struct AltEntry {
    double low;   // perigee altitude, km
    double high;  // apogee altitude, km
    int id;       // object id
};

// One AVL rotation, recorded so the Data-Structures Lab can animate it.
struct RotationEvent {
    char kind;       // 'L' = left rotation, 'R' = right rotation
    int pivotId;     // id of the node that was rotated down
};

class AltitudeAVL {
public:
    AltitudeAVL() : root_(nullptr), size_(0), rotations_(0) {}
    ~AltitudeAVL() { destroy(root_); }
    AltitudeAVL(const AltitudeAVL&) = delete;
    AltitudeAVL& operator=(const AltitudeAVL&) = delete;

    // Returns false (and changes nothing) if the (low,id) key already exists.
    bool insert(const AltEntry& e) {
        lastRotations_.clear();
        bool inserted = false;
        root_ = insertRec(root_, e, inserted);
        if (inserted) ++size_;
        return inserted;
    }

    // Returns false if no entry with this (low,id) exists.
    bool remove(double low, int id) {
        lastRotations_.clear();
        bool removed = false;
        root_ = removeRec(root_, low, id, removed);
        if (removed) --size_;
        return removed;
    }

    bool contains(double low, int id) const {
        const Node* n = root_;
        while (n) {
            int c = compare(low, id, n->e.low, n->e.id);
            if (c == 0) return true;
            n = (c < 0) ? n->left : n->right;
        }
        return false;
    }

    void clear() {
        destroy(root_);
        root_ = nullptr;
        size_ = 0;
    }

    size_t size() const { return size_; }
    bool empty() const { return size_ == 0; }
    int height() const { return heightOf(root_); }
    long rotationCount() const { return rotations_; }
    const DynArray<RotationEvent>& lastRotations() const { return lastRotations_; }

    // Visit every entry whose altitude range [low,high] intersects [lo,hi].
    template <class F>
    void queryOverlap(double lo, double hi, F&& visit) const {
        overlapRec(root_, lo, hi, visit);
    }

    // Visit every entry whose perigee altitude lies in [lo, hi).
    template <class F>
    void queryKeyRange(double lo, double hi, F&& visit) const {
        keyRangeRec(root_, lo, hi, visit);
    }

    // In-order traversal (ascending perigee altitude).
    template <class F>
    void inorder(F&& visit) const {
        inorderRec(root_, visit);
    }

    size_t countOverlap(double lo, double hi) const {
        size_t c = 0;
        queryOverlap(lo, hi, [&](const AltEntry&) { ++c; });
        return c;
    }

    size_t countKeyRange(double lo, double hi) const {
        size_t c = 0;
        queryKeyRange(lo, hi, [&](const AltEntry&) { ++c; });
        return c;
    }

    // Self-check used by the unit tests: BST order, AVL balance, cached
    // heights and cached maxHigh must all be consistent.
    bool validate() const {
        const AltEntry* prev = nullptr;
        return validateRec(root_, prev) >= 0;
    }

    // JSON picture of the tree (used by the Lab page).
    void toJson(std::string& out) const { jsonRec(root_, out); }

private:
    struct Node {
        AltEntry e;
        int height;
        double maxHigh;
        Node* left;
        Node* right;
    };

    static int compare(double al, int aid, double bl, int bid) {
        if (al < bl) return -1;
        if (al > bl) return 1;
        if (aid < bid) return -1;
        if (aid > bid) return 1;
        return 0;
    }

    static int heightOf(const Node* n) { return n ? n->height : 0; }
    static int balanceOf(const Node* n) {
        return n ? heightOf(n->left) - heightOf(n->right) : 0;
    }

    static void update(Node* n) {
        int hl = heightOf(n->left), hr = heightOf(n->right);
        n->height = 1 + (hl > hr ? hl : hr);
        double m = n->e.high;
        if (n->left && n->left->maxHigh > m) m = n->left->maxHigh;
        if (n->right && n->right->maxHigh > m) m = n->right->maxHigh;
        n->maxHigh = m;
    }

    static void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }

    //        y                x
    //       / \              / \.
    //      x   C   --->     A   y
    //     / \                  / \.
    //    A   B                B   C
    Node* rotateRight(Node* y) {
        Node* x = y->left;
        y->left = x->right;
        x->right = y;
        update(y);
        update(x);
        ++rotations_;
        lastRotations_.push_back(RotationEvent{'R', y->e.id});
        return x;
    }

    Node* rotateLeft(Node* x) {
        Node* y = x->right;
        x->right = y->left;
        y->left = x;
        update(x);
        update(y);
        ++rotations_;
        lastRotations_.push_back(RotationEvent{'L', x->e.id});
        return y;
    }

    Node* rebalance(Node* n) {
        update(n);
        int bf = balanceOf(n);
        if (bf > 1) {                                   // left-heavy
            if (balanceOf(n->left) < 0) n->left = rotateLeft(n->left);   // LR case
            return rotateRight(n);                                       // LL case
        }
        if (bf < -1) {                                  // right-heavy
            if (balanceOf(n->right) > 0) n->right = rotateRight(n->right);  // RL case
            return rotateLeft(n);                                           // RR case
        }
        return n;
    }

    Node* insertRec(Node* n, const AltEntry& e, bool& inserted) {
        if (!n) {
            inserted = true;
            Node* fresh = new Node{e, 1, e.high, nullptr, nullptr};
            return fresh;
        }
        int c = compare(e.low, e.id, n->e.low, n->e.id);
        if (c < 0)
            n->left = insertRec(n->left, e, inserted);
        else if (c > 0)
            n->right = insertRec(n->right, e, inserted);
        else
            return n;  // duplicate key: ignore
        return rebalance(n);
    }

    static Node* minNode(Node* n) {
        while (n->left) n = n->left;
        return n;
    }

    Node* removeRec(Node* n, double low, int id, bool& removed) {
        if (!n) return nullptr;
        int c = compare(low, id, n->e.low, n->e.id);
        if (c < 0) {
            n->left = removeRec(n->left, low, id, removed);
        } else if (c > 0) {
            n->right = removeRec(n->right, low, id, removed);
        } else {
            removed = true;
            if (!n->left || !n->right) {                // 0 or 1 child
                Node* child = n->left ? n->left : n->right;
                delete n;
                return child;
            }
            Node* succ = minNode(n->right);             // 2 children: use successor
            n->e = succ->e;
            bool dummy = false;
            n->right = removeRec(n->right, succ->e.low, succ->e.id, dummy);
        }
        return rebalance(n);
    }

    template <class F>
    void overlapRec(const Node* n, double lo, double hi, F& visit) const {
        if (!n) return;
        if (n->left && n->left->maxHigh >= lo) overlapRec(n->left, lo, hi, visit);
        if (n->e.low <= hi && n->e.high >= lo) visit(n->e);
        if (n->e.low <= hi && n->right && n->right->maxHigh >= lo)
            overlapRec(n->right, lo, hi, visit);
    }

    template <class F>
    void keyRangeRec(const Node* n, double lo, double hi, F& visit) const {
        if (!n) return;
        if (n->e.low >= lo) keyRangeRec(n->left, lo, hi, visit);
        if (n->e.low >= lo && n->e.low < hi) visit(n->e);
        if (n->e.low < hi) keyRangeRec(n->right, lo, hi, visit);
    }

    template <class F>
    void inorderRec(const Node* n, F& visit) const {
        if (!n) return;
        inorderRec(n->left, visit);
        visit(n->e);
        inorderRec(n->right, visit);
    }

    // Returns the height of the subtree, or -1 if any invariant is broken.
    int validateRec(const Node* n, const AltEntry*& prev) const {
        if (!n) return 0;
        int hl = validateRec(n->left, prev);
        if (hl < 0) return -1;
        if (prev && compare(prev->low, prev->id, n->e.low, n->e.id) >= 0) return -1;
        prev = &n->e;
        int hr = validateRec(n->right, prev);
        if (hr < 0) return -1;
        int diff = hl - hr;
        if (diff > 1 || diff < -1) return -1;
        int h = 1 + (hl > hr ? hl : hr);
        if (h != n->height) return -1;
        double m = n->e.high;
        if (n->left && n->left->maxHigh > m) m = n->left->maxHigh;
        if (n->right && n->right->maxHigh > m) m = n->right->maxHigh;
        if (m != n->maxHigh) return -1;
        return h;
    }

    void jsonRec(const Node* n, std::string& out) const {
        if (!n) {
            out += "null";
            return;
        }
        char buf[128];
        std::snprintf(buf, sizeof buf, "{\"key\":%.6g,\"id\":%d,\"h\":%d,\"bf\":%d,\"l\":", n->e.low,
                      n->e.id, n->height, balanceOf(n));
        out += buf;
        jsonRec(n->left, out);
        out += ",\"r\":";
        jsonRec(n->right, out);
        out += "}";
    }

    Node* root_;
    size_t size_;
    long rotations_;
    DynArray<RotationEvent> lastRotations_;
};

}  // namespace ds
