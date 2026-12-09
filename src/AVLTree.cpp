#成员二 用AVL树实现对周围地点的记录
#include "AvlSpatialIndex.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "Travel.h"

namespace weekend {
namespace {

// 取较小的每纬度米数，让纬度筛选略宽于 Haversine 搜索圆。
constexpr double metersPerLatitudeDegree = 110000.0;

bool validPoint(const GeoPoint& point) {
    return std::isfinite(point.latitude) && std::isfinite(point.longitude) &&
           point.latitude >= -90.0 && point.latitude <= 90.0 &&
           point.longitude >= -180.0 && point.longitude <= 180.0;
}

} // namespace

struct AvlSpatialIndex::Node {
    POIId id;
    GeoPoint location;
    int height = 1;
    NodePtr left;
    NodePtr right;

    explicit Node(const POI& poi) : id(poi.id), location(poi.location) {}
};

AvlSpatialIndex::AvlSpatialIndex(const std::vector<POI>& pois) {
    for (const POI& poi : pois) {
        if (validPoint(poi.location)) {
            root_ = insert(std::move(root_), poi);
        }
    }
}

AvlSpatialIndex::~AvlSpatialIndex() = default;

int AvlSpatialIndex::height(const NodePtr& node) {
    return node ? node->height : 0;
}

void AvlSpatialIndex::updateHeight(Node& node) {
    node.height = 1 + std::max(height(node.left), height(node.right));
}

int AvlSpatialIndex::balanceFactor(const Node& node) {
    return height(node.left) - height(node.right);
}

AvlSpatialIndex::NodePtr AvlSpatialIndex::rotateLeft(NodePtr node) {
    NodePtr newRoot = std::move(node->right);
    node->right = std::move(newRoot->left);
    updateHeight(*node);
    newRoot->left = std::move(node);
    updateHeight(*newRoot);
    return newRoot;
}

AvlSpatialIndex::NodePtr AvlSpatialIndex::rotateRight(NodePtr node) {
    NodePtr newRoot = std::move(node->left);
    node->left = std::move(newRoot->right);
    updateHeight(*node);
    newRoot->right = std::move(node);
    updateHeight(*newRoot);
    return newRoot;
}

AvlSpatialIndex::NodePtr AvlSpatialIndex::insert(NodePtr node, const POI& poi) {
    if (!node) {
        return std::make_unique<Node>(poi);
    }

    // 先比较纬度，纬度相同时再比较地点 ID。
    const double latitude = poi.location.latitude;
    const double nodeLatitude = node->location.latitude;
    if (latitude < nodeLatitude ||
        (latitude == nodeLatitude && poi.id < node->id)) {
        node->left = insert(std::move(node->left), poi);
    } else if (latitude > nodeLatitude ||
               (latitude == nodeLatitude && poi.id > node->id)) {
        node->right = insert(std::move(node->right), poi);
    } else {
        return node;
    }

    updateHeight(*node);
    const int balance = balanceFactor(*node);
    if (balance > 1) {
        if (balanceFactor(*node->left) < 0) {
            node->left = rotateLeft(std::move(node->left));
        }
        return rotateRight(std::move(node));
    }
    if (balance < -1) {
        if (balanceFactor(*node->right) > 0) {
            node->right = rotateRight(std::move(node->right));
        }
        return rotateLeft(std::move(node));
    }
    return node;
}

std::vector<POIId> AvlSpatialIndex::searchNearby(
    const GeoPoint& center, double radiusMeters) const {
    std::vector<POIId> result;
    if (!validPoint(center) || !std::isfinite(radiusMeters) || radiusMeters < 0.0) {
        return result;
    }

    const double latitudeOffset = radiusMeters / metersPerLatitudeDegree;
    collectNearby(root_.get(), center, radiusMeters,
                  center.latitude - latitudeOffset,
                  center.latitude + latitudeOffset, result);
    return result;
}

void AvlSpatialIndex::collectNearby(
    const Node* node, const GeoPoint& center, double radiusMeters,
    double minLatitude, double maxLatitude, std::vector<POIId>& result) {
    if (!node) {
        return;
    }

    const double latitude = node->location.latitude;
    if (latitude >= minLatitude) {
        collectNearby(node->left.get(), center, radiusMeters, minLatitude, maxLatitude, result);
    }
    if (latitude >= minLatitude && latitude <= maxLatitude &&
        geographicDistanceMeters(center, node->location) <= radiusMeters) {
        result.push_back(node->id);
    }
    if (latitude <= maxLatitude) {
        collectNearby(node->right.get(), center, radiusMeters, minLatitude, maxLatitude, result);
    }
}

} // namespace weekend
