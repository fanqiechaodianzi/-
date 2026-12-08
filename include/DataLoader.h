#pragma once

#include <string>
#include <vector>

#include "Models.h"

namespace weekend {
namespace detail {

// 从 OSM CSV 读取并标准化 POI。
// 本函数属于成员1模块内部接口，不改变项目约定的 POIRepository 公共接口。
// 文件无法打开、缺少必要表头或 CSV 结构损坏时抛出 std::runtime_error。
std::vector<POI> loadPOIsFromCSV(const std::string& filename);

} // namespace detail
} // namespace weekend
