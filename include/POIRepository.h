#pragma once

#include <array>
#include <cstddef>
#include <string>
#include <vector>

#include "HashTable.h"
#include "Models.h"

namespace weekend {

class POIRepository {
public:
    POIRepository() = default;

    // 加载并标准化 CSV。建议在程序启动阶段调用一次；规划过程中不要重新加载。
    void loadCSV(const std::string& filename);

    // 返回全部标准化 POI 的只读线性表。
    const std::vector<POI>& all() const;

    // 按真实 OSM POI ID 查找；不存在时返回 nullptr。
    const POI* findById(const POIId& id) const;

    // 按名称关键词查找，返回真实 POIId；支持 UTF-8 子串匹配，ASCII 部分不区分大小写。
    std::vector<POIId> findByName(const std::string& keyword) const;

    // 按 Models.h 中的 POICategory 查找，返回真实 POIId。
    std::vector<POIId> findByCategory(POICategory category) const;

private:
    static constexpr std::size_t categoryCount_ =
        static_cast<std::size_t>(POICategory::Other) + 1;

    std::vector<POI> pois_;
    HashTable<POIId, std::size_t> idToIndex_;
    std::array<std::vector<POIId>, categoryCount_> categoryIndex_{};

    static bool containsCaseInsensitiveAscii(const std::string& text,
                                             const std::string& keyword);
};

} // namespace weekend
