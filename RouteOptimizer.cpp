#include "RouteOptimizer.h"
#include "WeightedGraph.h"
#include <vector>
#include <algorithm>
#include <set>
#include <climits>

namespace weekend
{
    namespace
    {
        RouteDraft buildDraft(const std::vector<int>& idxes, const WeightedGraph& g, int mealIdx = -1)
        {
            RouteDraft d;
            for (size_t i = 0; i < idxes.size(); i++)
            {
                RouteStop s;
                s.poiId = g.getPOIId(idxes[i]);
                s.type = (i == mealIdx) ? StopType::Meal : StopType::Activity;
                if (i > 0)
                {
                    auto cost = g.getCost(idxes[i - 1], idxes[i]);
                    s.travelMinutesFromPrevious = cost.minutes;
                    s.distanceFromPreviousMeters = cost.distanceMeters;
                }
                d.stops.push_back(s);
            }
            return d;
        }

        std::vector<int> getMandatoryIndices(const UserRequest& req, const WeightedGraph& g)
        {
            std::vector<int> res;
            for (auto& id : req.mandatoryPOIIds)
            {
                int idx = g.getIndex(id);
                if (idx >= 0) res.push_back(idx);
            }
            return res;
        }

        std::vector<int> getRestaurantIndices(const std::vector<Candidate>& cand, const WeightedGraph& g)
        {
            std::vector<int> res;
            for (int i = 0; i < (int)cand.size(); i++)
            {
                if (cand[i].poi.category == POICategory::Restaurant)
                {
                    int idx = g.getIndex(cand[i].poi.id);
                    if (idx >= 0) res.push_back(idx);
                }
            }
            return res;
        }

        std::vector<int> nearestNeighbor(int start, const std::vector<int>& points, const WeightedGraph& g)
        {
            std::vector<int> route;
            std::set<int> remain(points.begin(), points.end());

            int cur = start;
            route.push_back(cur);
            remain.erase(cur);

            while (!remain.empty())
            {
                int bestNext = -1;
                int bestTime = INT_MAX;
                for (int next : remain)
                {
                    int t = g.getCost(cur, next).minutes;
                    if (t < bestTime)
                    {
                        bestTime = t;
                        bestNext = next;
                    }
                }
                if (bestNext == -1) break;
                route.push_back(bestNext);
                remain.erase(bestNext);
                cur = bestNext;
            }
            return route;
        }

        int totalTravelMinutes(const std::vector<int>& route, const WeightedGraph& g)
        {
            int total = 0;
            for (size_t i = 1; i < route.size(); i++)
            {
                total += g.getCost(route[i - 1], route[i]).minutes;
            }
            return total;
        }

        // 2-opt 路线优化：反转连续区间，降低总移动时间
        std::vector<int> twoOpt(std::vector<int> route, const WeightedGraph& g)
        {
            int n = (int)route.size();
            if (n <= 2) return route;

            bool improved = true;
            while (improved)
            {
                improved = false;
                for (int i = 0; i < n - 1; i++)
                {
                    for (int j = i + 1; j < n; j++)
                    {
                        std::vector<int> newRoute = route;
                        std::reverse(newRoute.begin() + i, newRoute.begin() + j + 1);

                        if (totalTravelMinutes(newRoute, g) < totalTravelMinutes(route, g))
                        {
                            route = newRoute;
                            improved = true;
                        }
                    }
                }
            }
            return route;
        }

        int findMealIndex(const std::vector<int>& route, int restaurantIdx)
        {
            for (int i = 0; i < (int)route.size(); i++)
            {
                if (route[i] == restaurantIdx) return i;
            }
            return -1;
        }
    }

    PlanResult generatePlans(const UserRequest& req, const std::vector<Candidate>& candidates, const RouteEvaluator& evaluate)
    {
        PlanResult res;
        if (candidates.empty())
        {
            res.success = false;
            res.warnings.push_back("Candidate list is empty");
            return res;
        }
        WeightedGraph g(candidates);

        std::vector<PlanStyle> styles{ PlanStyle::Relaxed, PlanStyle::Balanced, PlanStyle::Explorer };
        auto mandatory = getMandatoryIndices(req, g);
        auto restaurants = getRestaurantIndices(candidates, g);
        bool needMeal = (req.mealTiming != MealTiming::None);

        for (auto st : styles)
        {
            int totalTake = 3;
            if (st == PlanStyle::Relaxed) totalTake = 2;
            if (st == PlanStyle::Explorer) totalTake = 4;

            std::vector<int> basePoints = mandatory;
            for (int i = 0; i < (int)candidates.size() && (int)basePoints.size() < totalTake; i++)
            {
                int idx = g.getIndex(candidates[i].poi.id);
                if (idx < 0) continue;
                bool exist = false;
                for (int p : basePoints) if (p == idx) { exist = true; break; }
                if (exist) continue;
                if (candidates[i].poi.category == POICategory::Restaurant) continue;
                basePoints.push_back(idx);
            }

            std::optional<Plan> bestPlan;

            if (needMeal && !restaurants.empty())
            {
                for (int restIdx : restaurants)
                {
                    std::vector<int> points = basePoints;
                    int mealPos = -1;

                    switch (req.mealTiming)
                    {
                    case MealTiming::First:
                        points.insert(points.begin(), restIdx);
                        mealPos = 0;
                        break;
                    case MealTiming::Last:
                        points.push_back(restIdx);
                        mealPos = (int)points.size() - 1;
                        break;
                    case MealTiming::Middle:
                    case MealTiming::Flexible:
                    default:
                        mealPos = (int)points.size() / 2;
                        points.insert(points.begin() + mealPos, restIdx);
                        break;
                    }

                    int start = points.empty() ? 0 : points[0];
                    auto route = nearestNeighbor(start, points, g);
                    route = twoOpt(route, g);

                    int newMealPos = findMealIndex(route, restIdx);
                    auto draft = buildDraft(route, g, newMealPos);
                    auto opt = evaluate(draft, st);

                    if (opt.has_value() && opt->feasible)
                    {
                        if (!bestPlan.has_value() || opt->totalScore > bestPlan->totalScore)
                        {
                            bestPlan = opt;
                        }
                    }
                }
            }
            else
            {
                if (!basePoints.empty())
                {
                    auto route = nearestNeighbor(basePoints[0], basePoints, g);
                    route = twoOpt(route, g);

                    auto draft = buildDraft(route, g);
                    auto opt = evaluate(draft, st);
                    if (opt.has_value() && opt->feasible) bestPlan = opt;
                }
            }

            if (bestPlan.has_value())
            {
                res.plans.push_back(*bestPlan);
            }
        }

        res.success = !res.plans.empty();
        if (!res.success)
        {
            res.warnings.push_back("No feasible route found");
        }
        return res;
    }
}
