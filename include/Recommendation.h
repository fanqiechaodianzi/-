// 成员3：推荐模块
#pragma once

#include "Models.h"

#include <vector>

namespace weekend {

// 对候选 POI 计算兴趣分数，并按 POICategory 完成 Top-K 筛选。
//
// 返回结果按以下规则排序：
//   1. interestScore 从高到低；
//   2. 分数相同时 POI ID 从小到大。
//
// 必去地点不受 topKPerCategory 限制；
// 存在就餐需求时，餐厅类别至少保留一个候选。
std::vector<Candidate> rankCandidates(
    const UserRequest& request,
    const std::vector<POI>& pois,
    int topKPerCategory
);

} // namespace weekend
