#include "Models.h"
#include "Travel.h"
#include "WeightedGraph.h"
#include "RouteOptimizer.h"
#include <iostream>
#include <optional>
#include <functional>
#include <vector>

namespace weekend
{
    std::optional<Plan> mockEvaluator(const RouteDraft& draft, PlanStyle style)
    {
        if (draft.stops.empty()) return std::nullopt;
        Plan p;
        p.style = style;
        p.feasible = true;
        p.totalScore = 70.0;
        for (auto& s : draft.stops)
        {
            PlanStop ps;
            ps.poiId = s.poiId;
            ps.type = s.type;
            ps.travelMinutesFromPrevious = s.travelMinutesFromPrevious;
            ps.distanceFromPreviousMeters = s.distanceFromPreviousMeters;
            p.stops.push_back(ps);
        }
        return p;
    }
}

int main()
{
    using namespace weekend;
    std::vector<Candidate> cand;

    Candidate c1{};
    c1.poi.id = "p1";
    c1.poi.location.latitude = 39.12; c1.poi.location.longitude = 117.18;
    c1.interestScore = 90; c1.isMandatory = true;

    Candidate c2{};
    c2.poi.id = "p2";
    c2.poi.location.latitude = 39.13; c2.poi.location.longitude = 117.19;
    c2.interestScore = 80;

    Candidate c3{};
    c3.poi.id = "p3";
    c3.poi.location.latitude = 39.14; c3.poi.location.longitude = 117.20;
    c3.interestScore = 75;

    cand.push_back(c1);
    cand.push_back(c2);
    cand.push_back(c3);

    UserRequest req{};
    RouteEvaluator eval = mockEvaluator;
    auto ret = generatePlans(req, cand, eval);

    std::cout << "方案数量:" << ret.plans.size() << "\n";
    for (auto& pl : ret.plans)
    {
        std::cout << "---方案---\n";
        for (auto& stop : pl.stops)
        {
            std::cout << stop.poiId << " ";
        }
        std::cout << "\n";
    }
    std::cin.get();
    return 0;
}
