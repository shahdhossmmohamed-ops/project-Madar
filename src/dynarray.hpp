// ============================================================================
//  dynarray.hpp  --  A hand-written dynamic array (our own "vector").
//
//  Why we wrote it ourselves: the course forbids hiding the data-structure
//  implementation behind ready-made library containers, so every container used
//  by the core (heap storage, hash-table results, sorting buffers, ...) is
//  built on this class or on explicit linked nodes.
//
//  Complexity (n = size):
//     operator[]            O(1)
//     push_back             amortised O(1)  (capacity doubles when full)
//     pop_back              O(1)
//     reserve / copy        O(n)
//  Space: O(capacity), capacity < 2 * size after growth.
// ============================================================================
#pragma once
#include <cstddef>
#include <new>
#include <utility>

namespace ds {

template <typename T>
class DynArray {
public:
    DynArray() : data_(nullptr), size_(0), cap_(0) {}

    DynArray(const DynArray& other) : data_(nullptr), size_(0), cap_(0) {
        reserve(other.size_);
        for (size_t i = 0; i < other.size_; ++i) push_back(other.data_[i]);
    }

    DynArray(DynArray&& other) noexcept
        : data_(other.data_), size_(other.size_), cap_(other.cap_) {
        other.data_ = nullptr;
        other.size_ = 0;
        other.cap_ = 0;
    }

    DynArray& operator=(const DynArray& other) {
        if (this == &other) return *this;
        clear();
        reserve(other.size_);
        for (size_t i = 0; i < other.size_; ++i) push_back(other.data_[i]);
        return *this;
    }

    DynArray& operator=(DynArray&& other) noexcept {
        if (this == &other) return *this;
        release();
        data_ = other.data_;
        size_ = other.size_;
        cap_ = other.cap_;
        other.data_ = nullptr;
        other.size_ = 0;
        other.cap_ = 0;
        return *this;
    }

    ~DynArray() { release(); }

    // ---- element access ---------------------------------------------------
    T& operator[](size_t i) { return data_[i]; }
    const T& operator[](size_t i) const { return data_[i]; }
    T& back() { return data_[size_ - 1]; }
    const T& back() const { return data_[size_ - 1]; }
    T* data() { return data_; }
    const T* data() const { return data_; }
    T* begin() { return data_; }
    T* end() { return data_ + size_; }
    const T* begin() const { return data_; }
    const T* end() const { return data_ + size_; }

    // ---- capacity ---------------------------------------------------------
    size_t size() const { return size_; }
    size_t capacity() const { return cap_; }
    bool empty() const { return size_ == 0; }

    void reserve(size_t newCap) {
        if (newCap <= cap_) return;
        T* fresh = static_cast<T*>(::operator new(newCap * sizeof(T)));
        for (size_t i = 0; i < size_; ++i) {
            new (fresh + i) T(std::move(data_[i]));
            data_[i].~T();
        }
        ::operator delete(data_);
        data_ = fresh;
        cap_ = newCap;
    }

    // ---- modifiers --------------------------------------------------------
    void push_back(const T& v) {
        if (size_ == cap_) grow();
        new (data_ + size_) T(v);
        ++size_;
    }

    void push_back(T&& v) {
        if (size_ == cap_) grow();
        new (data_ + size_) T(std::move(v));
        ++size_;
    }

    void pop_back() {
        --size_;
        data_[size_].~T();
    }

    void clear() {
        for (size_t i = 0; i < size_; ++i) data_[i].~T();
        size_ = 0;
    }

    // Shrink to `n` elements (n <= size).  Used by the heap and the sorter.
    void truncate(size_t n) {
        while (size_ > n) pop_back();
    }

private:
    void grow() { reserve(cap_ == 0 ? 8 : cap_ * 2); }

    void release() {
        clear();
        ::operator delete(data_);
        data_ = nullptr;
        cap_ = 0;
    }

    T* data_;
    size_t size_;
    size_t cap_;
};

}  // namespace ds
