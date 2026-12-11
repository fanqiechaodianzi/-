// 成员5：应用主控

#pragma once

#include "Models.h"
#include "POIRepository.h"
#include "QuadTree.h"

namespace weekend {

// 根据用户需求，调用全部模块完成规划
PlanResult runPlanning(
    const UserRequest& request,
    const POIRepository& repository,
    const QuadTree& spatialIndex
);

} // namespace weekend
