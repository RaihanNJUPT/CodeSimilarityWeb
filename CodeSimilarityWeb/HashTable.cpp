/*
 * HashTable.cpp
 * Chained hash table with automatic rehashing (load factor ~0.75).
 *
 * The hash function is DJB2 (h = h*33 ^ c).  Rehashing preserves every
 * stored count, so the keyword and identifier tables remain correct
 * while growing.
 */
#include "HashTable.h"

// ---- Construction -------------------------------------------------------
HashTable::HashTable(int capacity)
    : capacity_(capacity > 0 ? capacity : 32),
      count_(0),
      buckets_(capacity_ > 0 ? capacity_ : 32)
{}

// ---- Private helpers ----------------------------------------------------
int HashTable::hashCode(const std::string& key) const {
    // DJB2:  h = 5381;  for each c:  h = h*33 ^ c
    unsigned long h = 5381;
    for (unsigned char c : key)
        h = ((h << 5) + h) ^ c;
    return static_cast<int>(h % static_cast<unsigned long>(capacity_));
}

std::list<HashTable::Entry>::iterator
HashTable::find(const std::string& key, int bucket) {
    for (auto it = buckets_[bucket].begin(); it != buckets_[bucket].end(); ++it)
        if (it->key == key) return it;
    return buckets_[bucket].end();
}

std::list<HashTable::Entry>::const_iterator
HashTable::find(const std::string& key, int bucket) const {
    for (auto it = buckets_[bucket].cbegin(); it != buckets_[bucket].cend(); ++it)
        if (it->key == key) return it;
    return buckets_[bucket].cend();
}

void HashTable::rehash(int newCapacity) {
    if (newCapacity <= capacity_) return;

    std::vector<std::list<Entry>> old = std::move(buckets_);
    capacity_  = newCapacity;
    buckets_.assign(newCapacity, {});
    count_     = 0;                       // recount while re-inserting

    for (auto& chain : old)
        for (auto& e : chain)
            buckets_[hashCode(e.key)].push_back(e), ++count_;
}

// ---- Core operations ----------------------------------------------------
void HashTable::insert(const std::string& key) {
    if (loadFactor() >= MAX_LOAD) rehash(capacity_ * 2);
    int bucket = hashCode(key);
    if (find(key, bucket) == buckets_[bucket].end()) {
        buckets_[bucket].emplace_back(key, 0);
        ++count_;
    }
}

bool HashTable::contains(const std::string& key) const {
    int bucket = hashCode(key);
    return find(key, bucket) != buckets_[bucket].cend();
}

int HashTable::get(const std::string& key) const {
    int bucket = hashCode(key);
    auto it = find(key, bucket);
    return (it != buckets_[bucket].cend()) ? it->value : 0;
}

void HashTable::increment(const std::string& key) {
    if (loadFactor() >= MAX_LOAD) rehash(capacity_ * 2);
    int bucket = hashCode(key);
    auto it = find(key, bucket);
    if (it == buckets_[bucket].end()) {
        buckets_[bucket].emplace_back(key, 1);
        ++count_;
    } else {
        ++it->value;
    }
}

void HashTable::resetCounts() {
    for (auto& chain : buckets_)
        for (auto& e : chain) e.value = 0;
}

// ---- Accessors ----------------------------------------------------------
std::vector<std::string> HashTable::keys() const {
    std::vector<std::string> result;
    result.reserve(count_);
    for (const auto& chain : buckets_)
        for (const auto& e : chain)
            result.push_back(e.key);
    return result;
}

// ---- Display ------------------------------------------------------------
void HashTable::print() const {
    std::cout << "HashTable (capacity=" << capacity_
              << ", entries=" << count_
              << ", load=" << std::fixed << std::setprecision(2)
              << loadFactor() << ")\n";
    for (int i = 0; i < capacity_; ++i) {
        if (buckets_[i].empty()) continue;
        std::cout << "  [" << std::setw(4) << i << "] ";
        bool first = true;
        for (const auto& e : buckets_[i]) {
            if (!first) std::cout << " -> ";
            std::cout << e.key << ":" << e.value;
            first = false;
        }
        std::cout << "\n";
    }
}
