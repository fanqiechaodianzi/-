// 成员3：推荐模块实现
#include "Recommendation.h"

#include "TopKHeap.h"

#include <cstddef>
#include <string>
#include <vector>

namespace weekend {
namespace {

constexpr double kMatchedInterestScore = 80.0;
constexpr double kUnmatchedInterestScore = 10.0;
constexpr double kNoInterestScore = 50.0;
constexpr double kPreferredPOIBonus = 20.0;
constexpr double kSharedInterestBonus = 10.0;
constexpr double kMinScore = 0.0;
constexpr double kMaxScore = 100.0;

constexpr std::size_t kPoiCategoryCount =
    static_cast<std::size_t>(POICategory::Other) + 1;

// POI ID 的升序比较器，用于排除集合、必去集合和结果去重集合。
struct IdLess {
    bool operator()(const POIId& lhs, const POIId& rhs) const {
        return lhs < rhs;
    }
};

// Candidate 的排名比较器：
// 分数高者优先；同分时 POI ID 小者优先。
// AvlRankTree 的中序遍历会直接输出这个顺序。
struct CandidateBetter {
    bool operator()(const Candidate& lhs, const Candidate& rhs) const {
        if (lhs.interestScore != rhs.interestScore) {
            return lhs.interestScore > rhs.interestScore;
        }
        return lhs.poi.id < rhs.poi.id;
    }
};

double clampScore(double score) {
    if (score < kMinScore) {
        return kMinScore;
    }
    if (score > kMaxScore) {
        return kMaxScore;
    }
    return score;
}

bool interestMatchesCategory(InterestType interest, POICategory category) {
    switch (interest) {
    case InterestType::Food:
        return category == POICategory::Restaurant;
    case InterestType::CafeBookstore:
        return category == POICategory::Cafe ||
               category == POICategory::Bookstore;
    case InterestType::Citywalk:
        return category == POICategory::HistoricSite ||
               category == POICategory::ScenicSpot ||
               category == POICategory::Park;
    case InterestType::Shopping:
        return category == POICategory::Shopping;
    case InterestType::Nature:
        return category == POICategory::Park ||
               category == POICategory::ScenicSpot;
    case InterestType::Culture:
        return category == POICategory::Museum ||
               category == POICategory::HistoricSite;
    case InterestType::Entertainment:
        return category == POICategory::Entertainment;
    }
    return false;
}

bool matchesAnyInterest(
    POICategory category,
    const std::vector<InterestType>& interests
) {
    for (InterestType interest : interests) {
        if (interestMatchesCategory(interest, category)) {
            return true;
        }
    }
    return false;
}

bool containsId(const std::vector<POIId>& ids, const POIId& target) {
    for (const POIId& id : ids) {
        if (id == target) {
            return true;
        }
    }
    return false;
}

double scoreForMember(const POI& poi, const MemberRequest& member) {
    double score = kNoInterestScore;

    if (!member.interests.empty()) {
        score = matchesAnyInterest(poi.category, member.interests)
                    ? kMatchedInterestScore
                    : kUnmatchedInterestScore;
    }

    if (containsId(member.preferredPOIIds, poi.id)) {
        score += kPreferredPOIBonus;
    }

    return clampScore(score);
}

Candidate makeCandidate(
    const POI& poi,
    const UserRequest& request,
    const AvlRankTree<POIId, IdLess>& mandatoryIds
) {
    Candidate candidate;
    candidate.poi = poi;
    candidate.isMandatory = mandatoryIds.contains(poi.id);

    if (request.members.empty()) {
        candidate.interestScore = kMinScore;
        return candidate;
    }

    double scoreSum = 0.0;
    candidate.memberScores.reserve(request.members.size());

    for (const MemberRequest& member : request.members) {
        const double score = scoreForMember(poi, member);
        candidate.memberScores.push_back({member.memberId, score});
        scoreSum += score;
    }

    double groupScore = scoreSum / static_cast<double>(request.members.size());

    // 匹配群体共同兴趣的 POI 在平均分基础上额外加 10 分。
    if (!request.sharedInterests.empty() &&
        matchesAnyInterest(poi.category, request.sharedInterests)) {
        groupScore += kSharedInterestBonus;
    }

    candidate.interestScore = clampScore(groupScore);
    return candidate;
}

std::size_t categoryIndex(POICategory category) {
    const std::size_t index = static_cast<std::size_t>(category);
    if (index >= kPoiCategoryCount) {
        return static_cast<std::size_t>(POICategory::Other);
    }
    return index;
}

} // namespace

std::vector<Candidate> rankCandidates(
    const UserRequest& request,
    const std::vector<POI>& pois,
    int topKPerCategory
) {
    if (request.members.empty() || pois.empty()) {
        return {};
    }

    // 排除、必去和去重都使用同一棵手写 AVL 树的查找能力。
    AvlRankTree<POIId, IdLess> excludedIds;
    AvlRankTree<POIId, IdLess> mandatoryIds;
    AvlRankTree<POIId, IdLess> seenIds;

    for (const POIId& id : request.excludedPOIIds) {
        excludedIds.insert(id);
    }
    for (const POIId& id : request.mandatoryPOIIds) {
        mandatoryIds.insert(id);
    }

    std::vector<Candidate> mandatoryCandidates;
    AvlRankTree<Candidate, CandidateBetter> categoryTrees[kPoiCategoryCount];

    for (const POI& poi : pois) {
        // 排除地点优先级最高，即使同时出现在必去列表也不能进入结果。
        if (excludedIds.contains(poi.id)) {
            continue;
        }

        // 相同 POI ID 只保留输入中第一次出现的记录。
        if (!seenIds.insert(poi.id)) {
            continue;
        }

        Candidate candidate = makeCandidate(poi, request, mandatoryIds);

        // 必去地点不占用普通类别的 Top-K 名额。
        if (candidate.isMandatory) {
            mandatoryCandidates.push_back(candidate);
        } else {
            categoryTrees[categoryIndex(poi.category)].insert(candidate);
        }
    }

    std::size_t normalCapacity = 0;
    if (topKPerCategory > 0) {
        normalCapacity = static_cast<std::size_t>(topKPerCategory);
    }

    // 最终结果也插入 AVL 树，利用中序遍历得到全局有序序列。
    AvlRankTree<Candidate, CandidateBetter> finalTree;
    AvlRankTree<POIId, IdLess> resultIds;

    for (const Candidate& candidate : mandatoryCandidates) {
        if (resultIds.insert(candidate.poi.id)) {
            finalTree.insert(candidate);
        }
    }

    for (std::size_t index = 0; index < kPoiCategoryCount; ++index) {
        std::size_t capacity = normalCapacity;

        // 存在就餐需求时，即使 K=0，餐厅类别也至少保留一个候选。
        if (index == static_cast<std::size_t>(POICategory::Restaurant) &&
            request.mealTiming != MealTiming::None) {
            if (capacity < 1) {
                capacity = 1;
            }
        }

        const std::vector<Candidate> categoryTopK =
            categoryTrees[index].topK(capacity);

        for (const Candidate& candidate : categoryTopK) {
            if (resultIds.insert(candidate.poi.id)) {
                finalTree.insert(candidate);
            }
        }
    }

    return finalTree.topK(finalTree.size());
}

} // namespace weekend
