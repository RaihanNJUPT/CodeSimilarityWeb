#pragma once
/*
 * HashTable.h
 * A chained hash table that maps string keys to integer counters.
 *
 * Used for:
 *   - the C++ keyword frequency table
 *   - the user-identifier frequency table
 *
 * Supports automatic rehashing when the load factor exceeds ~0.75,
 * plus a member-scoped counter so several tables can share the same
 * logical namespace without interference.
 */
#include <string>
#include <vector>
#include <list>
#include <iostream>
#include <iomanip>

class HashTable {
public:
    // ---- Public types -------------------------------------------------
    struct Entry {
        std::string key;
        int         value;
        Entry(const std::string& k, int v = 0) : key(k), value(v) {}
    };

    // ---- Construction -------------------------------------------------
    explicit HashTable(int capacity = 32);

    // ---- Core operations ---------------------------------------------
    void insert(const std::string& key);          // pre-insert with value 0
    bool contains(const std::string& key) const;  // key present?
    int  get(const std::string& key) const;       // 0 when absent
    void increment(const std::string& key);       // ++count (insert with 1)
    void resetCounts();                           // zero all values

    // ---- Accessors ----------------------------------------------------
    std::vector<std::string> keys() const;        // all keys, arbitrary order
    int    size()       const { return count_; }
    int    capacity()   const { return capacity_; }
    double loadFactor() const { return static_cast<double>(count_) / capacity_; }

    // ---- Display ------------------------------------------------------
    void print() const;

private:
    int                           capacity_;
    int                           count_;
    std::vector<std::list<Entry>> buckets_;

    static constexpr double MAX_LOAD = 0.75;

    int  hashCode(const std::string& key) const;
    void rehash(int newCapacity);

    std::list<Entry>::iterator       find(const std::string& key, int bucket);
    std::list<Entry>::const_iterator find(const std::string& key, int bucket) const;
};
