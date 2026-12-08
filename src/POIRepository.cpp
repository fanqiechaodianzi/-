#include "POIRepository.h"

#include "DataLoader.h"

#include <algorithm>
#include <cctype>
#include <stdexcept>
#include <utility>

namespace weekend {

void POIRepository::loadCSV(const std::string& filename) {
    // 先在局部变量中完成读取与索引构建，成功后再整体替换，避免加载失败时破坏旧数据。
    std::vector<POI> newPois = detail::loadPOIsFromCSV(filename);
    HashTable<POIId, std::size_t> newIdToIndex;
    std::array<std::vector<POIId>, categoryCount_> newCategoryIndex{};

    for (std::size_t i = 0; i < newPois.size(); ++i) {
        const POI& poi = newPois[i];
        if (!newIdToIndex.insert(poi.id, i)) {
            // DataLoader 已经去重；这里保留二次防护，避免索引与线性表不一致。
            continue;
        }

        const std::size_t categoryIndex = static_cast<std::size_t>(poi.category);
        if (categoryIndex < categoryCount_) {
            newCategoryIndex[categoryIndex].push_back(poi.id);
        }
    }

    pois_ = std::move(newPois);
    idToIndex_ = std::move(newIdToIndex);
    categoryIndex_ = std::move(newCategoryIndex);
}

const std::vector<POI>& POIRepository::all() const {
    return pois_;
}

const POI* POIRepository::findById(const POIId& id) const {
    const std::size_t* index = idToIndex_.find(id);
    if (index == nullptr || *index >= pois_.size()) return nullptr;
    return &pois_[*index];
}

bool POIRepository::containsCaseInsensitiveAscii(const std::string& text,
                                                 const std::string& keyword) {
    if (keyword.empty()) return true;

    auto asciiLower = [](unsigned char ch) {
        return static_cast<unsigned char>(std::tolower(ch));
    };

    if (keyword.size() > text.size()) return false;
    for (std::size_t start = 0; start + keyword.size() <= text.size(); ++start) {
        bool matches = true;
        for (std::size_t offset = 0; offset < keyword.size(); ++offset) {
            if (asciiLower(static_cast<unsigned char>(text[start + offset])) !=
                asciiLower(static_cast<unsigned char>(keyword[offset]))) {
                matches = false;
                break;
            }
        }
        if (matches) return true;
    }
    return false;
}

std::vector<POIId> POIRepository::findByName(const std::string& keyword) const {
    std::vector<POIId> result;
    if (keyword.empty()) return result;

    for (const POI& poi : pois_) {
        if (containsCaseInsensitiveAscii(poi.name, keyword)) {
            result.push_back(poi.id);
        }
    }
    return result;
}

std::vector<POIId> POIRepository::findByCategory(POICategory category) const {
    const std::size_t index = static_cast<std::size_t>(category);
    if (index >= categoryCount_) return {};
    return categoryIndex_[index];
}

} // namespace weekend
