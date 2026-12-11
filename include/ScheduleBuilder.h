// 成员5：行程构建
#pragma once

#include "Models.h"

#include <optional>
#include <string>
#include <vector>

namespace weekend {

// 检查用户请求是否合法。返回空列表表示检查通过。
std::vector<std::string> validateRequest(
    const UserRequest& request
);

// 为候选路线安排时间、检查约束并评分。
// 可行时返回完整的 Plan，不可行时返回 std::nullopt。
std::optional<Plan> evaluateRoute(
    const UserRequest& request,
    const std::vector<Candidate>& candidates,
    const RouteDraft& route,
    PlanStyle style
);

} // namespace weekend
