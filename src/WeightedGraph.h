#pragma once
#include "Models.h"
#include "Travel.h"
#include <vector>
#include <unordered_map>
#include <list>
namespace weekend
{
    class WeightedGraph
    {
    public:
        explicit WeightedGraph(const std::vector<Candidate>& candidates);
        TravelCost getCost(int u, int v)const;
        int getIndex(const POIId& id)const;
        POIId getPOIId(int idx)const;
        int size()const;
    private:
        std::vector<POIId> idList;
        std::unordered_map<POIId, int> idToIndex;
        std::vector<std::vector<TravelCost>> adjMatrix;
    };
}
