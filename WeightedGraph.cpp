#include "WeightedGraph.h"
namespace weekend
{
    WeightedGraph::WeightedGraph(const std::vector<Candidate>& candidates)
    {
        for (auto& c : candidates)
        {
            int idx = static_cast<int>(idList.size());
            idList.push_back(c.poi.id);
            idToIndex[c.poi.id] = idx;
        }
        int n = static_cast<int>(idList.size());
        adjMatrix.resize(n, std::vector<TravelCost>(n));
        for (int u = 0;u < n;u++)
        {
            auto& pu = candidates[u].poi.location;
            for (int v = 0;v < n;v++)
            {
                auto& pv = candidates[v].poi.location;
                adjMatrix[u][v] = estimateTravel(pu, pv, true);
            }
        }
    }
    TravelCost WeightedGraph::getCost(int u, int v)const { return adjMatrix[u][v]; }
    int WeightedGraph::getIndex(const POIId& id)const
    {
        auto it = idToIndex.find(id);
        return it == idToIndex.end() ? -1 : it->second;
    }
    POIId WeightedGraph::getPOIId(int idx)const
    {
        if (idx < 0 || idx >= (int)idList.size()) return "";
        return idList[idx];
    }
    int WeightedGraph::size()const { return static_cast<int>(idList.size()); }
}
