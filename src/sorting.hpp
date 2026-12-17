// ============================================================================
//  sorting.hpp  --  Manual QuickSort (no std::sort anywhere in the core).
//
//  Strategy
//    * median-of-three pivot (first, middle, last)  -> avoids the O(n^2)
//      behaviour on already-sorted input;
//    * Hoare-style partition that stops on equal keys -> balanced splits even
//      when many elements are equal (many objects share an altitude);
//    * recurse into the SMALLER half and loop on the larger one -> the call
//      stack never exceeds O(log n);
//    * insertion sort for tiny partitions (<= cutoff elements).
//
//  `before(a,b)` must be a strict weak ordering: "a belongs before b".
//
//  Complexity (n = elements):
//      average / expected     O(n log n)
//      worst case             O(n^2)  (very unlikely with median-of-three)
//      extra space            O(log n) stack, sorting is in place
//  QuickSort is NOT stable; callers that need determinism add a tie-breaker.
// ============================================================================
#pragma once

namespace ds {

// Observer hook so the Lab page can watch each partition step.
struct NullSortObserver {
    template <typename T>
    void onPartition(const T*, int, int, int) {}
};

namespace detail {

template <typename T, typename Before>
void insertionSort(T* a, int lo, int hi, Before& before) {
    for (int i = lo + 1; i <= hi; ++i) {
        T key = a[i];
        int j = i - 1;
        while (j >= lo && before(key, a[j])) {
            a[j + 1] = a[j];
            --j;
        }
        a[j + 1] = key;
    }
}

template <typename T>
void swapItems(T& x, T& y) {
    T tmp = x;
    x = y;
    y = tmp;
}

// Puts the median of a[lo], a[mid], a[hi] at a[hi-1] and returns the final
// pivot position after partitioning.  Requires hi - lo >= 2.
template <typename T, typename Before>
int partition(T* a, int lo, int hi, Before& before) {
    int mid = lo + (hi - lo) / 2;
    if (before(a[mid], a[lo])) swapItems(a[mid], a[lo]);
    if (before(a[hi], a[lo])) swapItems(a[hi], a[lo]);
    if (before(a[hi], a[mid])) swapItems(a[hi], a[mid]);
    // now a[lo] <= a[mid] <= a[hi]; hide the pivot next to the end
    swapItems(a[mid], a[hi - 1]);
    T pivot = a[hi - 1];
    int i = lo, j = hi - 1;
    for (;;) {
        while (before(a[++i], pivot)) {}
        while (before(pivot, a[--j])) {}
        if (i >= j) break;
        swapItems(a[i], a[j]);
    }
    swapItems(a[i], a[hi - 1]);
    return i;
}

template <typename T, typename Before, typename Obs>
void quickSortRange(T* a, int lo, int hi, Before& before, Obs* obs, int cutoff) {
    while (hi - lo + 1 > cutoff) {
        int p = partition(a, lo, hi, before);
        if (obs) obs->onPartition(a, lo, hi, p);
        // recurse into the smaller side, iterate on the larger one
        if (p - lo < hi - p) {
            quickSortRange(a, lo, p - 1, before, obs, cutoff);
            lo = p + 1;
        } else {
            quickSortRange(a, p + 1, hi, before, obs, cutoff);
            hi = p - 1;
        }
    }
    insertionSort(a, lo, hi, before);
}

}  // namespace detail

template <typename T, typename Before, typename Obs = NullSortObserver>
void quickSort(T* a, int n, Before before, Obs* obs = nullptr, int cutoff = 12) {
    if (n < 2) return;          // empty or single element: nothing to do
    if (cutoff < 3) cutoff = 3; // partition() needs at least 3 elements
    detail::quickSortRange(a, 0, n - 1, before, obs, cutoff);
}

}  // namespace ds
