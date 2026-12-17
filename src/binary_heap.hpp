// ============================================================================
//  binary_heap.hpp  --  Hand-written binary heap used as a PRIORITY QUEUE.
//
//  The heap is stored in an array: the children of index i are 2i+1 and 2i+2,
//  the parent is (i-1)/2.  The comparator `before(a, b)` answers
//  "should a leave the queue before b?", so
//       before = (a < b)  gives a min-heap,
//       before = (a > b)  gives a max-heap.
//  In this project it ranks predicted conjunctions: the highest collision
//  probability must be served first.
//
//  Complexity (n = elements):
//      push (sift-up)       O(log n)
//      pop  (sift-down)     O(log n)
//      top / size / empty   O(1)
//      draining all n       O(n log n)  (this is heap-sort)
//  Space: O(n).
// ============================================================================
#pragma once
#include <cstddef>
#include <utility>

#include "dynarray.hpp"

namespace ds {

struct SwapEvent {
    int a;  // index swapped with ...
    int b;  // ... this index
};

template <typename T, typename Before>
class BinaryHeap {
public:
    explicit BinaryHeap(Before before = Before()) : before_(before), swaps_(0) {}

    void push(const T& value) {
        swapLog_.clear();
        items_.push_back(value);
        siftUp(items_.size() - 1);
    }

    // Removes the highest-priority element into `out`.  Returns false on an
    // empty heap (callers must handle that case -- no exception is thrown).
    bool pop(T& out) {
        swapLog_.clear();
        if (items_.empty()) return false;
        out = items_[0];
        items_[0] = items_.back();
        items_.pop_back();
        if (!items_.empty()) siftDown(0);
        return true;
    }

    const T* top() const { return items_.empty() ? nullptr : &items_[0]; }
    size_t size() const { return items_.size(); }
    bool empty() const { return items_.empty(); }
    void clear() {
        items_.clear();
        swapLog_.clear();
    }

    const T& at(size_t i) const { return items_[i]; }
    long swapCount() const { return swaps_; }
    const DynArray<SwapEvent>& lastSwaps() const { return swapLog_; }

    // True if every parent has priority over both children (used by tests).
    bool isValidHeap() const {
        for (size_t i = 1; i < items_.size(); ++i)
            if (before_(items_[i], items_[(i - 1) / 2])) return false;
        return true;
    }

private:
    void swapAt(size_t i, size_t j) {
        T tmp = items_[i];
        items_[i] = items_[j];
        items_[j] = tmp;
        ++swaps_;
        swapLog_.push_back(SwapEvent{static_cast<int>(i), static_cast<int>(j)});
    }

    void siftUp(size_t i) {
        while (i > 0) {
            size_t parent = (i - 1) / 2;
            if (!before_(items_[i], items_[parent])) break;
            swapAt(i, parent);
            i = parent;
        }
    }

    void siftDown(size_t i) {
        size_t n = items_.size();
        for (;;) {
            size_t l = 2 * i + 1, r = l + 1, best = i;
            if (l < n && before_(items_[l], items_[best])) best = l;
            if (r < n && before_(items_[r], items_[best])) best = r;
            if (best == i) break;
            swapAt(i, best);
            i = best;
        }
    }

    DynArray<T> items_;
    Before before_;
    long swaps_;
    DynArray<SwapEvent> swapLog_;
};

}  // namespace ds
