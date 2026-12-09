#pragma once

#include <memory>
#include <vector>

#include "Models.h"

namespace weekend {

class AvlSpatialIndex {
public:
    explicit AvlSpatialIndex(const std::vector<POI>& pois);
    ~AvlSpatialIndex();

    std::vector<POIId> searchNearby(
        const GeoPoint& center, double radiusMeters) const;

private:
    struct Node;
    using NodePtr = std::unique_ptr<Node>;
    NodePtr root_;

    static int height(const NodePtr& node);
    static void updateHeight(Node& node);
    static int balanceFactor(const Node& node);
    static NodePtr rotateLeft(NodePtr node);
    static NodePtr rotateRight(NodePtr node);
    static NodePtr insert(NodePtr node, const POI& poi);

    static void collectNearby(
        const Node* node, const GeoPoint& center, double radiusMeters,
        double minLatitude, double maxLatitude, std::vector<POIId>& result);
};

} // namespace weekend

