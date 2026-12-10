// 成员5：公共数据结构定义
#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace weekend {

// Models.h v1.0
// 公共数据结构定义。字段按项目 PDF 中的 v1.0 版本落地。

// ==========================================
// 1. 基础类型
// ==========================================
using POIId = std::string;
using MemberId = std::string;
using MinuteOfDay = int;

// ==========================================
// 2. 枚举类型
// ==========================================
enum class RequestMode {
    Single,
    Group
};

enum class POICategory {
    Restaurant,
    Cafe,
    Bookstore,
    Shopping,
    Park,
    Museum,
    Entertainment,
    HistoricSite,
    ScenicSpot,
    Other
};

enum class InterestType {
    Food,
    CafeBookstore,
    Citywalk,
    Shopping,
    Nature,
    Culture,
    Entertainment
};

enum class MealTiming {
    None,
    First,
    Middle,
    Last,
    Flexible
};

enum class PlanStyle {
    Relaxed,
    Balanced,
    Explorer
};

enum class StopType {
    Activity,
    Meal
};

// ==========================================
// 3. 地理位置与 POI
// ==========================================
struct GeoPoint {
    double latitude = 0.0;
    double longitude = 0.0;
};

struct POI {
    POIId id;
    std::string name;
    POICategory category = POICategory::Other;
    GeoPoint location;
    std::string address;
};

// ==========================================
// 4. 用户需求
// ==========================================
struct MemberRequest {
    MemberId memberId;
    std::string displayName;
    std::string startLocationName;
    GeoPoint startLocation;
    MinuteOfDay availableStartMinute = 0;
    MinuteOfDay availableEndMinute = 0;
    std::vector<InterestType> interests;

    // 个人软偏好
    std::vector<POIId> preferredPOIIds;
    bool returnToStart = false;
};

struct UserRequest {
    RequestMode mode = RequestMode::Single;
    std::string activityDate;
    std::vector<MemberRequest> members;

    // 发起人设置的共同时间范围
    MinuteOfDay windowStartMinute = 0;
    MinuteOfDay windowEndMinute = 1440;
    MealTiming mealTiming = MealTiming::None;

    // 硬约束
    std::vector<POIId> mandatoryPOIIds;

    // 用户明确排除的地点
    std::vector<POIId> excludedPOIIds;
    std::vector<InterestType> sharedInterests;
    bool allowDiscovery = true;
};

// ==========================================
// 5. 候选地点与推荐评分
// ==========================================
struct MemberPreferenceScore {
    MemberId memberId;
    double score = 0.0;
};

struct Candidate {
    POI poi;
    double interestScore = 0.0;
    bool isMandatory = false;
    std::vector<MemberPreferenceScore> memberScores;
};

// ==========================================
// 6. 移动成本
// ==========================================
struct TravelCost {
    double distanceMeters = 0.0;
    int minutes = 0;
};

// ==========================================
// 7. 路线草案（成员 4 输出给成员 5）
// ==========================================
struct RouteStop {
    POIId poiId;
    StopType type = StopType::Activity;

    // 第一个地点的以下两个字段均为 0
    int travelMinutesFromPrevious = 0;
    double distanceFromPreviousMeters = 0.0;
};

struct RouteDraft {
    std::vector<RouteStop> stops;
};

// ==========================================
// 8. 行程时间表
// ==========================================
struct PlanStop {
    POIId poiId;
    StopType type = StopType::Activity;
    MinuteOfDay arrivalMinute = 0;
    MinuteOfDay departureMinute = 0;
    int stayMinutes = 0;
    int travelMinutesFromPrevious = 0;
    double distanceFromPreviousMeters = 0.0;
};

// ==========================================
// 9. 成员满意度与出行成本
// ==========================================
struct MemberEvaluation {
    MemberId memberId;
    double satisfactionScore = 0.0;
    int estimatedOutboundMinutes = 0;
    int estimatedReturnMinutes = 0;
};

// ==========================================
// 10. 完整行程
// ==========================================
struct Plan {
    PlanStyle style = PlanStyle::Balanced;
    std::vector<PlanStop> stops;

    // 第一项活动开始时间
    MinuteOfDay startMinute = 0;

    // 最后一项活动结束后，加上预留机动时间
    MinuteOfDay endMinute = 0;
    int totalTravelMinutes = 0;
    int totalStayMinutes = 0;
    int bufferMinutes = 0;
    int totalDurationMinutes = 0;
    double totalScore = 0.0;
    bool feasible = false;
    std::vector<POIId> unmetMandatoryPOIIds;
    std::vector<MemberEvaluation> memberEvaluations;
    std::vector<std::string> explanations;
};

// ==========================================
// 11. 最终规划结果
// ==========================================
struct PlanResult {
    bool success = false;

    // 最多三套可行方案
    std::vector<Plan> plans;
    std::vector<std::string> warnings;
};

// ==========================================
// 12. 路线评价回调接口
// ==========================================
// 成员 4 调用成员 5 的评价函数。
// 可行：返回完整 Plan。
// 不可行：返回 std::nullopt。
using RouteEvaluator = std::function<std::optional<Plan>(
    const RouteDraft&,
    PlanStyle
)>;

} // namespace weekend
