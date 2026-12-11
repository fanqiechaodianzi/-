// 成员5：行程构建实现
#include "ScheduleBuilder.h"
#include "Travel.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace weekend {
namespace {

constexpr int kMinutesPerDay = 24 * 60;
constexpr int kMealStayMinutes = 60;
constexpr int kMinimumStayMinutes = 20;
constexpr std::size_t kCategoryCount =
    static_cast<std::size_t>(POICategory::Other) + 1;

using CandidateIndex = std::unordered_map<POIId, const Candidate*>;

struct StyleSettings {
    int stayAdjustment;
    int bufferPercent;
    int maxBuffer;
    double coverageWeight;
    double interestWeight;
    double travelWeight;
    double varietyWeight;
    double fairnessWeight;
};

std::optional<StyleSettings> settingsFor(PlanStyle style)
{
    switch (style) {
    case PlanStyle::Relaxed:
        return StyleSettings{10, 10, 30, .15, .20, .35, .10, .20};
    case PlanStyle::Balanced:
        return StyleSettings{0, 7, 20, .20, .25, .20, .15, .20};
    case PlanStyle::Explorer:
        return StyleSettings{-10, 4, 12, .25, .25, .10, .25, .15};
    }
    return std::nullopt;
}

bool validWindow(int start, int end)
{
    return 0 <= start && start < end && end <= kMinutesPerDay;
}

bool validPoint(const GeoPoint& point)
{
    return std::isfinite(point.latitude) && std::isfinite(point.longitude)
        && std::abs(point.latitude) <= 90.0
        && std::abs(point.longitude) <= 180.0;
}

bool validDate(const std::string& date)
{
    if (date.size() != 10 || date[4] != '-' || date[7] != '-') {
        return false;
    }
    for (std::size_t i = 0; i < date.size(); ++i) {
        if (i != 4 && i != 7 && (date[i] < '0' || date[i] > '9')) {
            return false;
        }
    }
    const int year = std::stoi(date.substr(0, 4));
    const int month = std::stoi(date.substr(5, 2));
    const int day = std::stoi(date.substr(8, 2));
    if (year == 0 || month < 1 || month > 12) {
        return false;
    }
    constexpr std::array<int, 12> days{31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    const bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    const int maxDay = days[month - 1] + (month == 2 && leap ? 1 : 0);
    return day >= 1 && day <= maxDay;
}

bool validMealTiming(MealTiming timing)
{
    switch (timing) {
    case MealTiming::None:
    case MealTiming::First:
    case MealTiming::Middle:
    case MealTiming::Last:
    case MealTiming::Flexible:
        return true;
    }
    return false;
}

int defaultStay(POICategory category)
{
    switch (category) {
    case POICategory::Restaurant: return 60;
    case POICategory::Cafe: return 45;
    case POICategory::Bookstore: return 40;
    case POICategory::Shopping: return 60;
    case POICategory::Park: return 60;
    case POICategory::Museum: return 75;
    case POICategory::HistoricSite: return 30;
    default: return 45;
    }
}

bool mealPositionAllowed(MealTiming timing, std::optional<std::size_t> position,
                         std::size_t count)
{
    if (!position) {
        return timing == MealTiming::None;
    }
    switch (timing) {
    case MealTiming::First: return *position == 0;
    case MealTiming::Middle: return *position > 0 && *position + 1 < count;
    case MealTiming::Last: return *position + 1 == count;
    case MealTiming::Flexible: return true;
    case MealTiming::None: return false;
    }
    return false;
}

bool validRoute(const UserRequest& request, const RouteDraft& route,
                const CandidateIndex& byId)
{
    if (route.stops.empty()) {
        return false;
    }
    const std::unordered_set<POIId> excluded(
        request.excludedPOIIds.begin(), request.excludedPOIIds.end());
    std::unordered_set<POIId> visited;
    std::optional<std::size_t> meal;
    for (std::size_t i = 0; i < route.stops.size(); ++i) {
        const RouteStop& stop = route.stops[i];
        const auto found = byId.find(stop.poiId);
        if (found == byId.end() || excluded.count(stop.poiId) != 0
            || !visited.insert(stop.poiId).second
            || stop.travelMinutesFromPrevious < 0
            || stop.travelMinutesFromPrevious > kMinutesPerDay
            || !std::isfinite(stop.distanceFromPreviousMeters)
            || stop.distanceFromPreviousMeters < 0.0) {
            return false;
        }
        const auto category = static_cast<std::size_t>(found->second->poi.category);
        if (category >= kCategoryCount || !validPoint(found->second->poi.location)) {
            return false;
        }
        if (i == 0 && (stop.travelMinutesFromPrevious != 0
                       || stop.distanceFromPreviousMeters != 0.0)) {
            return false;
        }
        if (stop.type == StopType::Meal) {
            if (meal || found->second->poi.category != POICategory::Restaurant) {
                return false;
            }
            meal = i;
        } else if (stop.type != StopType::Activity) {
            return false;
        }
    }
    for (const POIId& id : request.mandatoryPOIIds) {
        if (visited.count(id) == 0) {
            return false;
        }
    }
    return mealPositionAllowed(request.mealTiming, meal, route.stops.size());
}

bool validCommute(int minutes)
{
    return 0 <= minutes && minutes <= kMinutesPerDay;
}

std::optional<int> setCommonWindow(const UserRequest& request,
                                   const GeoPoint& first, const GeoPoint& last,
                                   Plan& plan)
{
    int earliest = request.windowStartMinute;
    int latest = request.windowEndMinute;
    for (const MemberRequest& member : request.members) {
        // 通勤调用成员四提供的估算接口。站点间移动已在 RouteDraft 中。
        const int outbound = estimateTravel(member.startLocation, first, false).minutes;
        const int returnMinutes = member.returnToStart
            ? estimateTravel(last, member.startLocation, false).minutes : 0;
        if (!validCommute(outbound) || !validCommute(returnMinutes)) {
            return std::nullopt;
        }
        earliest = std::max(earliest, member.availableStartMinute + outbound);
        latest = std::min(latest, member.availableEndMinute - returnMinutes);
        MemberEvaluation evaluation;
        evaluation.memberId = member.memberId;
        evaluation.estimatedOutboundMinutes = outbound;
        evaluation.estimatedReturnMinutes = returnMinutes;
        plan.memberEvaluations.push_back(evaluation);
    }
    if (earliest >= latest) {
        return std::nullopt;
    }
    plan.startMinute = earliest;
    return latest;
}

bool buildTimeTable(const RouteDraft& route, const CandidateIndex& byId,
                    const StyleSettings& style, int latest, Plan& plan)
{
    int current = plan.startMinute;
    for (const RouteStop& stop : route.stops) {
        const auto category = byId.at(stop.poiId)->poi.category;
        const int stay = stop.type == StopType::Meal ? kMealStayMinutes
            : std::max(kMinimumStayMinutes, defaultStay(category) + style.stayAdjustment);
        const int travel = stop.travelMinutesFromPrevious;
        if (travel + stay > latest - current) {
            return false;
        }

        PlanStop scheduled;
        scheduled.poiId = stop.poiId;
        scheduled.type = stop.type;
        scheduled.arrivalMinute = current + travel;
        scheduled.departureMinute = scheduled.arrivalMinute + stay;
        scheduled.stayMinutes = stay;
        scheduled.travelMinutesFromPrevious = travel;
        scheduled.distanceFromPreviousMeters = stop.distanceFromPreviousMeters;
        plan.stops.push_back(scheduled);

        current = scheduled.departureMinute;
        plan.totalTravelMinutes += travel;
        plan.totalStayMinutes += stay;
    }

    // 机动时间随共同可用时长变化。行程接近上限时只保留实际有的余量。
    const int desiredBuffer = std::min(style.maxBuffer,
        (latest - plan.startMinute) * style.bufferPercent / 100);
    plan.bufferMinutes = std::min(desiredBuffer, latest - current);
    plan.endMinute = current + plan.bufferMinutes;
    plan.totalDurationMinutes = plan.totalTravelMinutes + plan.totalStayMinutes
        + plan.bufferMinutes;
    return true;
}

double percent(double value)
{
    return std::isfinite(value) ? std::clamp(value, 0.0, 100.0) : 0.0;
}

bool matchesInterest(InterestType interest, POICategory category)
{
    switch (interest) {
    case InterestType::Food: return category == POICategory::Restaurant;
    case InterestType::CafeBookstore:
        return category == POICategory::Cafe || category == POICategory::Bookstore;
    case InterestType::Citywalk:
        return category == POICategory::HistoricSite || category == POICategory::ScenicSpot
            || category == POICategory::Park;
    case InterestType::Shopping: return category == POICategory::Shopping;
    case InterestType::Nature:
        return category == POICategory::Park || category == POICategory::ScenicSpot;
    case InterestType::Culture:
        return category == POICategory::Museum || category == POICategory::HistoricSite;
    case InterestType::Entertainment: return category == POICategory::Entertainment;
    }
    return false;
}

using CategoryScores = std::array<double, kCategoryCount>;

double meanCategoryScore(const CategoryScores& scores)
{
    double sum = 0;
    int count = 0;
    for (const double score : scores) {
        if (score >= 0) {
            sum += score;
            ++count;
        }
    }
    return count == 0 ? 0.0 : sum / count;
}

double memberScore(const Candidate& candidate, const MemberId& memberId)
{
    for (const MemberPreferenceScore& entry : candidate.memberScores) {
        if (entry.memberId == memberId) {
            return percent(entry.score);
        }
    }
    // 若推荐模块尚未提供个人分，使用其地点综合分作为默认值。
    return percent(candidate.interestScore);
}

int distanceFromWindow(int minute, int start, int end)
{
    return std::max({0, start - minute, minute - end});
}

void scorePlan(const UserRequest& request, const CandidateIndex& byId,
               const StyleSettings& style, Plan& plan)
{
    std::unordered_set<InterestType> selected(request.sharedInterests.begin(),
                                             request.sharedInterests.end());
    for (const MemberRequest& member : request.members) {
        selected.insert(member.interests.begin(), member.interests.end());
    }
    std::unordered_set<InterestType> covered;
    CategoryScores categoryScores;
    categoryScores.fill(-1.0);
    std::vector<CategoryScores> personalScores(request.members.size(), categoryScores);
    std::size_t activityCount = 0;
    std::unordered_set<POICategory> activityCategories;
    int mealDistance = 0;
    for (const PlanStop& stop : plan.stops) {
        const Candidate& candidate = *byId.at(stop.poiId);
        const POICategory category = candidate.poi.category;
        const auto index = static_cast<std::size_t>(category);
        categoryScores[index] = std::max(categoryScores[index], percent(candidate.interestScore));
        for (std::size_t i = 0; i < request.members.size(); ++i) {
            double& score = personalScores[i][index];
            score = std::max(score, memberScore(candidate, request.members[i].memberId));
        }
        for (const InterestType interest : selected) {
            if (matchesInterest(interest, category)) {
                covered.insert(interest);
            }
        }
        if (stop.type == StopType::Activity) {
            ++activityCount;
            activityCategories.insert(category);
        } else {
            const int midpoint = stop.arrivalMinute + stop.stayMinutes / 2;
            const int lunch = distanceFromWindow(midpoint, 11 * 60 + 30, 13 * 60 + 30);
            const int dinner = distanceFromWindow(midpoint, 17 * 60 + 30, 19 * 60 + 30);
            mealDistance = std::min(lunch, dinner);
            plan.explanations.push_back(lunch <= dinner ? "本方案安排午餐。" : "本方案安排晚餐。");
        }
    }

    // 同类别只取最高分，重复安排同类地点不会累加满意度。
    double totalSatisfaction = 0.0;
    double minimumSatisfaction = 100.0;
    int longestCommute = 0;
    for (std::size_t i = 0; i < request.members.size(); ++i) {
        MemberEvaluation& evaluation = plan.memberEvaluations[i];
        evaluation.satisfactionScore = meanCategoryScore(personalScores[i]);
        totalSatisfaction += evaluation.satisfactionScore;
        minimumSatisfaction = std::min(minimumSatisfaction, evaluation.satisfactionScore);
        longestCommute = std::max(longestCommute,
            evaluation.estimatedOutboundMinutes + evaluation.estimatedReturnMinutes);
    }

    const double coverage = selected.empty() ? 50.0 : 100.0 * covered.size() / selected.size();
    const double interest = meanCategoryScore(categoryScores);
    const double travel = 100.0 * plan.totalStayMinutes
        / (plan.totalStayMinutes + plan.totalTravelMinutes);
    const double variety = percent((activityCount + activityCategories.size()) * 12.5);
    const double commuteScore = percent(100.0 - longestCommute * (100.0 / 120.0));
    const double fairness = .40 * (totalSatisfaction / request.members.size())
        + .35 * minimumSatisfaction + .25 * commuteScore;
    // 偏离常规就餐时段仅扣分，不作为拒绝路线的条件。
    const double mealPenalty = std::min(10.0, mealDistance / 9.0);
    plan.totalScore = percent(style.coverageWeight * coverage
        + style.interestWeight * interest + style.travelWeight * travel
        + style.varietyWeight * variety + style.fairnessWeight * fairness - mealPenalty);

    if (!selected.empty()) {
        plan.explanations.push_back("覆盖 " + std::to_string(covered.size()) + "/"
            + std::to_string(selected.size()) + " 项已选兴趣。");
    }
    plan.explanations.push_back("站点之间预计移动 " + std::to_string(plan.totalTravelMinutes)
        + " 分钟，预留 " + std::to_string(plan.bufferMinutes) + " 分钟机动时间。");
    if (mealDistance > 0) {
        plan.explanations.push_back("预计就餐时段偏离常规午餐或晚餐时间。");
    }
}

} // namespace

std::vector<std::string> validateRequest(const UserRequest& request)
{
    std::vector<std::string> errors;
    const auto count = request.members.size();
    switch (request.mode) {
    case RequestMode::Single:
        if (count != 1) errors.push_back("单人模式需要恰好一名成员。");
        break;
    case RequestMode::Group:
        if (count < 2) errors.push_back("多人模式至少需要两名成员。");
        break;
    default:
        errors.push_back("无法识别使用模式。");
    }
    if (!validDate(request.activityDate)) {
        errors.push_back("活动日期必须是有效的 YYYY-MM-DD 日期。");
    }
    const bool validCommon = validWindow(request.windowStartMinute, request.windowEndMinute);
    if (!validCommon) {
        errors.push_back("共同活动时间必须在同一天内，且开始时间早于结束时间。");
    }
    if (!validMealTiming(request.mealTiming)) {
        errors.push_back("无法识别就餐安排。");
    }

    int earliest = request.windowStartMinute;
    int latest = request.windowEndMinute;
    bool allMemberWindowsValid = true;
    std::unordered_set<MemberId> memberIds;
    for (std::size_t i = 0; i < count; ++i) {
        const MemberRequest& member = request.members[i];
        const std::string label = "第 " + std::to_string(i + 1) + " 名成员";
        if (member.memberId.empty() || !memberIds.insert(member.memberId).second) {
            errors.push_back(label + "的 ID 为空或与其他成员重复。");
        }
        if (!validPoint(member.startLocation)) {
            errors.push_back(label + "的出发坐标无效。");
        }
        if (!validWindow(member.availableStartMinute, member.availableEndMinute)) {
            errors.push_back(label + "的可用时间范围无效。");
            allMemberWindowsValid = false;
        }
        earliest = std::max(earliest, member.availableStartMinute);
        latest = std::min(latest, member.availableEndMinute);
    }
    if (count != 0 && validCommon && allMemberWindowsValid && earliest >= latest) {
        errors.push_back("成员可用时间与活动时间范围没有共同交集。");
    }

    const std::unordered_set<POIId> excluded(
        request.excludedPOIIds.begin(), request.excludedPOIIds.end());
    std::unordered_set<POIId> mandatory;
    for (const POIId& id : request.mandatoryPOIIds) {
        if (id.empty()) {
            errors.push_back("必去地点 ID 不能为空。");
        } else if (!mandatory.insert(id).second) {
            errors.push_back("必去地点 ID 重复：" + id);
        } else if (excluded.count(id) != 0) {
            errors.push_back("同一地点同时被设为必去和排除：" + id);
        }
    }
    return errors;
}

std::optional<Plan> evaluateRoute(const UserRequest& request,
                                  const std::vector<Candidate>& candidates,
                                  const RouteDraft& route, PlanStyle style)
{
    const auto settings = settingsFor(style);
    if (!settings || !validateRequest(request).empty()) {
        return std::nullopt;
    }

    CandidateIndex byId;
    byId.reserve(candidates.size());
    for (const Candidate& candidate : candidates) {
        byId.emplace(candidate.poi.id, &candidate);
    }
    if (!validRoute(request, route, byId)) {
        return std::nullopt;
    }

    Plan plan;
    plan.style = style;
    const GeoPoint& first = byId.at(route.stops.front().poiId)->poi.location;
    const GeoPoint& last = byId.at(route.stops.back().poiId)->poi.location;
    const auto latest = setCommonWindow(request, first, last, plan);
    if (!latest || !buildTimeTable(route, byId, *settings, *latest, plan)) {
        return std::nullopt;
    }

    scorePlan(request, byId, *settings, plan);
    plan.feasible = true;
    return plan;
}

} // namespace weekend

