#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <list>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace weekend {

// 自主实现的通用哈希表：使用拉链法解决哈希冲突。
// Weekend Explorer 中主要用于 POIId(std::string) -> vector 下标。
template <typename Key, typename Value>
class HashTable {
public:
    explicit HashTable(std::size_t initialBucketCount = 17,
                       double maxLoadFactor = 0.75)
        : buckets_(initialBucketCount == 0 ? 1 : initialBucketCount),
          maxLoadFactor_(maxLoadFactor > 0.0 ? maxLoadFactor : 0.75),
          size_(0) {}

    // 插入成功返回 true；键已存在时不覆盖旧值并返回 false。
    bool insert(const Key& key, const Value& value) {
        if (find(key) != nullptr) {
            return false;
        }

        ensureCapacityForOneMore();
        const std::size_t index = bucketIndex(key);
        buckets_[index].push_back(Entry{key, value});
        ++size_;
        return true;
    }

    // 查找成功返回指向值的指针；失败返回 nullptr。
    Value* find(const Key& key) {
        const std::size_t index = bucketIndex(key);
        for (Entry& entry : buckets_[index]) {
            if (entry.key == key) {
                return &entry.value;
            }
        }
        return nullptr;
    }

    const Value* find(const Key& key) const {
        const std::size_t index = bucketIndex(key);
        for (const Entry& entry : buckets_[index]) {
            if (entry.key == key) {
                return &entry.value;
            }
        }
        return nullptr;
    }

    bool contains(const Key& key) const { return find(key) != nullptr; }

    std::size_t size() const noexcept { return size_; }
    std::size_t bucketCount() const noexcept { return buckets_.size(); }
    bool empty() const noexcept { return size_ == 0; }

    double loadFactor() const noexcept {
        return buckets_.empty()
            ? 0.0
            : static_cast<double>(size_) / static_cast<double>(buckets_.size());
    }

    double maxLoadFactor() const noexcept { return maxLoadFactor_; }

    void clear() {
        for (auto& bucket : buckets_) {
            bucket.clear();
        }
        size_ = 0;
    }

private:
    struct Entry {
        Key key;
        Value value;
    };

    std::vector<std::list<Entry>> buckets_;
    double maxLoadFactor_;
    std::size_t size_;

    // 对字符串键使用 FNV-1a；其他键类型回退到 std::hash。
    static std::size_t hashKey(const Key& key) {
        if constexpr (std::is_same<Key, std::string>::value) {
            constexpr std::uint64_t offsetBasis = 14695981039346656037ULL;
            constexpr std::uint64_t prime = 1099511628211ULL;
            std::uint64_t hash = offsetBasis;
            for (unsigned char ch : key) {
                hash ^= static_cast<std::uint64_t>(ch);
                hash *= prime;
            }
            return static_cast<std::size_t>(hash);
        } else {
            return std::hash<Key>{}(key);
        }
    }

    std::size_t bucketIndex(const Key& key) const {
        return hashKey(key) % buckets_.size();
    }

    static bool isPrime(std::size_t value) {
        if (value < 2) return false;
        if (value == 2) return true;
        if (value % 2 == 0) return false;
        for (std::size_t divisor = 3; divisor <= value / divisor; divisor += 2) {
            if (value % divisor == 0) return false;
        }
        return true;
    }

    static std::size_t nextPrime(std::size_t value) {
        if (value <= 2) return 2;
        if (value % 2 == 0) ++value;
        while (!isPrime(value)) value += 2;
        return value;
    }

    void ensureCapacityForOneMore() {
        const double projectedLoad =
            static_cast<double>(size_ + 1) / static_cast<double>(buckets_.size());
        if (projectedLoad > maxLoadFactor_) {
            rehash(nextPrime(buckets_.size() * 2 + 1));
        }
    }

    void rehash(std::size_t newBucketCount) {
        std::vector<std::list<Entry>> newBuckets(newBucketCount);
        for (const auto& bucket : buckets_) {
            for (const Entry& entry : bucket) {
                const std::size_t index = hashKey(entry.key) % newBucketCount;
                newBuckets[index].push_back(entry);
            }
        }
        buckets_.swap(newBuckets);
    }
};

} // namespace weekend
