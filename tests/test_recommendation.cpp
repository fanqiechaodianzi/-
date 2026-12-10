// 成员3：推荐模块测试
#include "Recommendation.h"
#include "TopKHeap.h"

#include <cmath>
#include <iostream>
#include <string>
#include <vector>

namespace {

using namespace weekend;

int g_failures = 0;

void check(bool condition, const std::string& expression, int line) {
    if (!condition) {
        std::cerr << "FAIL line " << line << ": " << expression << '\n';
        ++g_failures;
    }
}

#define CHECK(expression) check((expression), #expression, __LINE__)

bool nearlyEqual(double lhs, double rhs) {
    return std::fabs(lhs - rhs) < 1e-9;
}

POI makePOI(
    const std::string& id,
    POICategory category,
    const std::string& name = ""
) {
    POI poi;
    poi.id = id;
    poi.name = name.empty() ? id : name;
    poi.category = category;
    poi.location = {39.1, 117.2};
    return poi;
}

MemberRequest makeMember(
    const std::string& id,
    const std::vector<InterestType>& interests,
    const std::vector<POIId>& preferred = {}
) {
    MemberRequest member;
    member.memberId = id;
    member.displayName = id;
    member.interests = interests;
    member.preferredPOIIds = preferred;
    return member;
}

UserRequest makeRequest(const std::vector<MemberRequest>& members) {
    UserRequest request;
    request.mode = members.size() == 1 ? RequestMode::Single : RequestMode::Group;
    request.members = members;
    return request;
}

const Candidate* findCandidate(
    const std::vector<Candidate>& candidates,
    const POIId& id
) {
    for (const Candidate& candidate : candidates) {
        if (candidate.poi.id == id) {
            return &candidate;
        }
    }
    return nullptr;
}

double memberScore(const Candidate& candidate, const MemberId& memberId) {
    for (const MemberPreferenceScore& score : candidate.memberScores) {
        if (score.memberId == memberId) {
            return score.score;
        }
    }
    return -1.0;
}

std::vector<POIId> candidateIds(const std::vector<Candidate>& candidates) {
    std::vector<POIId> ids;
    for (const Candidate& candidate : candidates) {
        ids.push_back(candidate.poi.id);
    }
    return ids;
}

struct DescendingInt {
    bool operator()(int lhs, int rhs) const {
        return lhs > rhs;
    }
};

void testAvlCore() {
    AvlRankTree<int, DescendingInt> tree;
    for (int value : {30, 20, 10, 40, 50, 25, 5, 35, 45, 60, 30}) {
        tree.insert(value);
    }

    CHECK(tree.size() == 10);
    CHECK(tree.contains(25));
    CHECK(!tree.contains(99));
    CHECK(tree.topK(4) == std::vector<int>({60, 50, 45, 40}));

    std::vector<int> all;
    tree.forEachInOrder([&all](int value) {
        all.push_back(value);
        return true;
    });
    CHECK(all.size() == 10);
    CHECK(all.front() == 60 && all.back() == 5);

    AvlRankTree<int, DescendingInt> many;
    for (int value = 1; value <= 1024; ++value) {
        many.insert(value);
    }
    const double logBound = 2.0 * std::log2(static_cast<double>(many.size() + 1));
    CHECK(static_cast<double>(many.height()) <= logBound + 1.0);
}

void testSingleMemberScoring() {
    UserRequest request = makeRequest({makeMember("M1", {InterestType::Food})});
    const std::vector<POI> pois = {
        makePOI("R1", POICategory::Restaurant),
        makePOI("P1", POICategory::Park),
        makePOI("C1", POICategory::Cafe)
    };

    const std::vector<Candidate> result = rankCandidates(request, pois, 10);
    CHECK(result.size() == 3);
    CHECK(!result.empty() && result.front().poi.id == "R1");

    const Candidate* restaurant = findCandidate(result, "R1");
    const Candidate* park = findCandidate(result, "P1");
    const Candidate* cafe = findCandidate(result, "C1");
    CHECK(restaurant != nullptr && park != nullptr && cafe != nullptr);
    if (restaurant != nullptr && park != nullptr && cafe != nullptr) {
        CHECK(nearlyEqual(restaurant->interestScore, 80.0));
        CHECK(nearlyEqual(park->interestScore, 10.0));
        CHECK(nearlyEqual(cafe->interestScore, 10.0));
    }
}

void testNoInterestsAndPreferredBonus() {
    UserRequest request = makeRequest({
        makeMember("M1", {}, {"P-UNMATCHED", "R-PREFERRED"})
    });
    const std::vector<POI> pois = {
        makePOI("P-NORMAL", POICategory::Park),
        makePOI("P-UNMATCHED", POICategory::Park),
        makePOI("R-PREFERRED", POICategory::Restaurant)
    };

    const std::vector<Candidate> result = rankCandidates(request, pois, 10);
    const Candidate* normal = findCandidate(result, "P-NORMAL");
    const Candidate* preferred = findCandidate(result, "P-UNMATCHED");
    const Candidate* preferredRestaurant = findCandidate(result, "R-PREFERRED");

    CHECK(normal != nullptr && preferred != nullptr && preferredRestaurant != nullptr);
    if (normal != nullptr && preferred != nullptr && preferredRestaurant != nullptr) {
        CHECK(nearlyEqual(normal->interestScore, 50.0));
        CHECK(nearlyEqual(preferred->interestScore, 70.0));
        CHECK(nearlyEqual(preferredRestaurant->interestScore, 70.0));
    }
}

void testCitywalkMapping() {
    UserRequest request = makeRequest({makeMember("M1", {InterestType::Citywalk})});
    const std::vector<POI> pois = {
        makePOI("H1", POICategory::HistoricSite),
        makePOI("P1", POICategory::Park),
        makePOI("M1", POICategory::Museum)
    };

    const std::vector<Candidate> result = rankCandidates(request, pois, 10);
    const Candidate* historic = findCandidate(result, "H1");
    const Candidate* park = findCandidate(result, "P1");
    const Candidate* museum = findCandidate(result, "M1");

    CHECK(historic != nullptr && park != nullptr && museum != nullptr);
    if (historic != nullptr && park != nullptr && museum != nullptr) {
        CHECK(nearlyEqual(historic->interestScore, 80.0));
        CHECK(nearlyEqual(park->interestScore, 80.0));
        CHECK(nearlyEqual(museum->interestScore, 10.0));
    }
}

void testGroupDifferentInterests() {
    UserRequest request = makeRequest({
        makeMember("FOOD", {InterestType::Food}),
        makeMember("NATURE", {InterestType::Nature})
    });
    const std::vector<POI> pois = {
        makePOI("R1", POICategory::Restaurant),
        makePOI("P1", POICategory::Park)
    };

    const std::vector<Candidate> result = rankCandidates(request, pois, 10);
    const Candidate* restaurant = findCandidate(result, "R1");
    const Candidate* park = findCandidate(result, "P1");

    CHECK(restaurant != nullptr && park != nullptr);
    if (restaurant != nullptr && park != nullptr) {
        CHECK(nearlyEqual(memberScore(*restaurant, "FOOD"), 80.0));
        CHECK(nearlyEqual(memberScore(*restaurant, "NATURE"), 10.0));
        CHECK(nearlyEqual(restaurant->interestScore, 45.0));
        CHECK(nearlyEqual(park->interestScore, 45.0));
    }
}

void testGroupSharedInterestAndCap() {
    UserRequest request = makeRequest({
        makeMember("A", {InterestType::Food}, {"R1"}),
        makeMember("B", {InterestType::Food}, {"R1"})
    });
    request.sharedInterests = {InterestType::Food};

    const std::vector<POI> pois = {makePOI("R1", POICategory::Restaurant)};
    const std::vector<Candidate> result = rankCandidates(request, pois, 10);

    CHECK(result.size() == 1);
    if (!result.empty()) {
        CHECK(nearlyEqual(result.front().interestScore, 100.0));
        CHECK(nearlyEqual(memberScore(result.front(), "A"), 100.0));
        CHECK(nearlyEqual(memberScore(result.front(), "B"), 100.0));
    }
}

void testPerCategoryTopK() {
    UserRequest request = makeRequest({makeMember("M1", {})});
    const std::vector<POI> pois = {
        makePOI("R1", POICategory::Restaurant),
        makePOI("R2", POICategory::Restaurant),
        makePOI("R3", POICategory::Restaurant),
        makePOI("P1", POICategory::Park),
        makePOI("P2", POICategory::Park),
        makePOI("P3", POICategory::Park),
        makePOI("C1", POICategory::Cafe)
    };

    const std::vector<Candidate> result = rankCandidates(request, pois, 2);
    CHECK(candidateIds(result) ==
          std::vector<POIId>({"C1", "P1", "P2", "R1", "R2"}));
}

void testMandatoryLowScoreRetained() {
    UserRequest request = makeRequest({makeMember("M1", {InterestType::Nature})});
    request.mandatoryPOIIds = {"MAND-Z"};
    const std::vector<POI> pois = {
        makePOI("MUSEUM-A", POICategory::Museum),
        makePOI("MAND-Z", POICategory::Museum),
        makePOI("P1", POICategory::Park)
    };

    const std::vector<Candidate> result = rankCandidates(request, pois, 1);
    const Candidate* mandatory = findCandidate(result, "MAND-Z");
    const Candidate* ordinaryMuseum = findCandidate(result, "MUSEUM-A");
    const Candidate* park = findCandidate(result, "P1");

    CHECK(mandatory != nullptr && ordinaryMuseum != nullptr && park != nullptr);
    if (mandatory != nullptr) {
        CHECK(mandatory->isMandatory);
        CHECK(nearlyEqual(mandatory->interestScore, 10.0));
    }
}

void testRestaurantRetainedForMealWithZeroK() {
    UserRequest request = makeRequest({makeMember("M1", {InterestType::Nature})});
    request.mealTiming = MealTiming::Middle;
    const std::vector<POI> pois = {
        makePOI("R2", POICategory::Restaurant),
        makePOI("R1", POICategory::Restaurant),
        makePOI("P1", POICategory::Park)
    };

    const std::vector<Candidate> result = rankCandidates(request, pois, 0);
    CHECK(candidateIds(result) == std::vector<POIId>({"R1"}));
}

void testNoMealWithZeroK() {
    UserRequest request = makeRequest({makeMember("M1", {})});
    request.mealTiming = MealTiming::None;
    const std::vector<POI> pois = {makePOI("R1", POICategory::Restaurant)};
    CHECK(rankCandidates(request, pois, 0).empty());
}

void testKGreaterThanCandidateCount() {
    UserRequest request = makeRequest({makeMember("M1", {})});
    const std::vector<POI> pois = {
        makePOI("A", POICategory::Park),
        makePOI("B", POICategory::Park)
    };
    CHECK(candidateIds(rankCandidates(request, pois, 99)) ==
          std::vector<POIId>({"A", "B"}));
}

void testEmptyAndInvalidInputs() {
    UserRequest request = makeRequest({makeMember("M1", {})});
    CHECK(rankCandidates(request, {}, 5).empty());

    UserRequest noMembers;
    const std::vector<POI> pois = {makePOI("A", POICategory::Park)};
    CHECK(rankCandidates(noMembers, pois, 5).empty());
}

void testEqualScoresUsePOIIdOrder() {
    UserRequest request = makeRequest({makeMember("M1", {})});
    const std::vector<POI> pois = {
        makePOI("B", POICategory::Park),
        makePOI("A", POICategory::Park),
        makePOI("C", POICategory::Park)
    };
    CHECK(candidateIds(rankCandidates(request, pois, 2)) ==
          std::vector<POIId>({"A", "B"}));
}

void testDuplicateAndExcluded() {
    UserRequest request = makeRequest({makeMember("M1", {})});
    request.excludedPOIIds = {"X"};
    const std::vector<POI> pois = {
        makePOI("A", POICategory::Park, "first"),
        makePOI("A", POICategory::Park, "second"),
        makePOI("X", POICategory::Park, "excluded"),
        makePOI("B", POICategory::Park, "b")
    };

    const std::vector<Candidate> result = rankCandidates(request, pois, 10);
    CHECK(candidateIds(result) == std::vector<POIId>({"A", "B"}));
    const Candidate* duplicate = findCandidate(result, "A");
    CHECK(duplicate != nullptr && duplicate->poi.name == "first");
}

void testExcludedWinsOverMandatoryConflict() {
    UserRequest request = makeRequest({makeMember("M1", {})});
    request.mandatoryPOIIds = {"X"};
    request.excludedPOIIds = {"X"};
    const std::vector<POI> pois = {makePOI("X", POICategory::Park)};
    CHECK(rankCandidates(request, pois, 10).empty());
}

void run(const std::string& name, void (*test)()) {
    const int before = g_failures;
    test();
    if (g_failures == before) {
        std::cout << "[PASS] " << name << '\n';
    } else {
        std::cout << "[FAIL] " << name << '\n';
    }
}

} // namespace

int main() {
    run("AVL core", testAvlCore);
    run("single member scoring", testSingleMemberScoring);
    run("no interests and preferred bonus", testNoInterestsAndPreferredBonus);
    run("citywalk mapping", testCitywalkMapping);
    run("group different interests", testGroupDifferentInterests);
    run("group shared interest and cap", testGroupSharedInterestAndCap);
    run("per-category top-k", testPerCategoryTopK);
    run("mandatory low score retained", testMandatoryLowScoreRetained);
    run("restaurant retained with K=0", testRestaurantRetainedForMealWithZeroK);
    run("no meal with K=0", testNoMealWithZeroK);
    run("K greater than candidate count", testKGreaterThanCandidateCount);
    run("empty and invalid inputs", testEmptyAndInvalidInputs);
    run("equal scores order", testEqualScoresUsePOIIdOrder);
    run("duplicate and excluded", testDuplicateAndExcluded);
    run("excluded wins over mandatory", testExcludedWinsOverMandatoryConflict);

    if (g_failures != 0) {
        std::cerr << g_failures << " assertion(s) failed\n";
        return 1;
    }
    std::cout << "All recommendation tests passed\n";
    return 0;
}
