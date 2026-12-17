// ============================================================================
//  hash_table.hpp  --  Dynamic hash table with separate chaining and REHASHING.
//
//  * Buckets are singly linked lists of nodes we allocate ourselves.
//  * The number of buckets is always a power of two, so the bucket index is
//    `hash & (buckets-1)`.
//  * When the load factor (size / buckets) would exceed 0.75 the table doubles
//    its bucket array and relinks every node ("rehash").  Because of this the
//    cost of insertion is amortised O(1) even though one insertion in a while
//    costs O(n).
//  * Erased/cleared nodes go to a free list and are reused (no malloc churn
//    when the table is rebuilt thousands of times, as the conjunction grid is).
//
//  Complexity (n = elements, load factor kept <= 0.75):
//      insert / find / erase   O(1) average,  O(n) worst case (all keys collide)
//      rehash                  O(n), but amortised O(1) per insertion
//      clear                   O(n + buckets)
//  Space: O(n + buckets).
// ============================================================================
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

namespace ds {

// 64-bit finaliser from SplitMix64: spreads nearby integers over all bits.
inline uint64_t mix64(uint64_t x) {
    x += 0x9e3779b97f4a7c15ULL;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
}

template <typename K>
struct Hasher;

template <>
struct Hasher<int> {
    size_t operator()(int k) const { return static_cast<size_t>(mix64(static_cast<uint64_t>(static_cast<uint32_t>(k)))); }
};

template <>
struct Hasher<long long> {
    size_t operator()(long long k) const { return static_cast<size_t>(mix64(static_cast<uint64_t>(k))); }
};

template <>
struct Hasher<std::string> {  // FNV-1a, then mixed
    size_t operator()(const std::string& s) const {
        uint64_t h = 1469598103934665603ULL;
        for (size_t i = 0; i < s.size(); ++i) {
            h ^= static_cast<unsigned char>(s[i]);
            h *= 1099511628211ULL;
        }
        return static_cast<size_t>(mix64(h));
    }
};

template <typename K, typename V, typename H = Hasher<K>>
class HashTable {
    struct Node {
        K key;
        V value;
        Node* next;
    };

public:
    explicit HashTable(size_t initialBuckets = 16)
        : buckets_(nullptr), nBuckets_(0), size_(0), rehashes_(0), freeList_(nullptr) {
        size_t b = 8;
        while (b < initialBuckets) b <<= 1;
        allocBuckets(b);
    }

    ~HashTable() {
        freeChains();
        while (freeList_) {
            Node* nx = freeList_->next;
            delete freeList_;
            freeList_ = nx;
        }
        delete[] buckets_;
    }

    HashTable(const HashTable&) = delete;
    HashTable& operator=(const HashTable&) = delete;

    // Insert only if the key is new.  Returns false when it already exists.
    bool insert(const K& key, const V& value) {
        size_t idx = indexOf(key);
        for (Node* n = buckets_[idx]; n; n = n->next)
            if (n->key == key) return false;
        addNode(idx, key, value);
        return true;
    }

    // Insert or overwrite.
    void put(const K& key, const V& value) {
        size_t idx = indexOf(key);
        for (Node* n = buckets_[idx]; n; n = n->next) {
            if (n->key == key) {
                n->value = value;
                return;
            }
        }
        addNode(idx, key, value);
    }

    V* find(const K& key) {
        for (Node* n = buckets_[indexOf(key)]; n; n = n->next)
            if (n->key == key) return &n->value;
        return nullptr;
    }

    const V* find(const K& key) const {
        for (const Node* n = buckets_[indexOf(key)]; n; n = n->next)
            if (n->key == key) return &n->value;
        return nullptr;
    }

    bool contains(const K& key) const { return find(key) != nullptr; }

    bool erase(const K& key) {
        size_t idx = indexOf(key);
        Node* prev = nullptr;
        for (Node* n = buckets_[idx]; n; prev = n, n = n->next) {
            if (n->key == key) {
                if (prev)
                    prev->next = n->next;
                else
                    buckets_[idx] = n->next;
                n->next = freeList_;
                freeList_ = n;
                --size_;
                return true;
            }
        }
        return false;
    }

    // Remove everything but keep the bucket array (fast re-use).
    void clear() {
        for (size_t i = 0; i < nBuckets_; ++i) {
            Node* n = buckets_[i];
            while (n) {
                Node* nx = n->next;
                n->next = freeList_;
                freeList_ = n;
                n = nx;
            }
            buckets_[i] = nullptr;
        }
        size_ = 0;
    }

    size_t size() const { return size_; }
    bool empty() const { return size_ == 0; }
    size_t bucketCount() const { return nBuckets_; }
    size_t rehashCount() const { return rehashes_; }
    double loadFactor() const { return static_cast<double>(size_) / static_cast<double>(nBuckets_); }

    size_t maxChainLength() const {
        size_t best = 0;
        for (size_t i = 0; i < nBuckets_; ++i) {
            size_t len = 0;
            for (const Node* n = buckets_[i]; n; n = n->next) ++len;
            if (len > best) best = len;
        }
        return best;
    }

    template <class F>
    void forEach(F&& visit) const {
        for (size_t i = 0; i < nBuckets_; ++i)
            for (const Node* n = buckets_[i]; n; n = n->next) visit(n->key, n->value);
    }

    // Visit the chain stored in one bucket (Lab visualisation).
    template <class F>
    void forEachInBucket(size_t bucket, F&& visit) const {
        for (const Node* n = buckets_[bucket]; n; n = n->next) visit(n->key, n->value);
    }

    size_t bucketOf(const K& key) const { return indexOf(key); }

private:
    size_t indexOf(const K& key) const { return hasher_(key) & (nBuckets_ - 1); }

    void allocBuckets(size_t count) {
        buckets_ = new Node*[count];
        for (size_t i = 0; i < count; ++i) buckets_[i] = nullptr;
        nBuckets_ = count;
    }

    void addNode(size_t idx, const K& key, const V& value) {
        if (static_cast<double>(size_ + 1) > kMaxLoad * static_cast<double>(nBuckets_)) {
            rehash(nBuckets_ * 2);
            idx = indexOf(key);
        }
        Node* n;
        if (freeList_) {
            n = freeList_;
            freeList_ = n->next;
            n->key = key;
            n->value = value;
        } else {
            n = new Node{key, value, nullptr};
        }
        n->next = buckets_[idx];
        buckets_[idx] = n;
        ++size_;
    }

    // Double the bucket array and relink every node: O(n).
    void rehash(size_t newCount) {
        Node** old = buckets_;
        size_t oldCount = nBuckets_;
        allocBuckets(newCount);
        for (size_t i = 0; i < oldCount; ++i) {
            Node* n = old[i];
            while (n) {
                Node* nx = n->next;
                size_t idx = hasher_(n->key) & (nBuckets_ - 1);
                n->next = buckets_[idx];
                buckets_[idx] = n;
                n = nx;
            }
        }
        delete[] old;
        ++rehashes_;
    }

    void freeChains() {
        for (size_t i = 0; i < nBuckets_; ++i) {
            Node* n = buckets_[i];
            while (n) {
                Node* nx = n->next;
                delete n;
                n = nx;
            }
            buckets_[i] = nullptr;
        }
    }

    static constexpr double kMaxLoad = 0.75;

    Node** buckets_;
    size_t nBuckets_;
    size_t size_;
    size_t rehashes_;
    Node* freeList_;
    H hasher_;
};

}  // namespace ds
