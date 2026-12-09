#include "AvlSpatialIndex.h"
#include "Travel.h"

#include <algorithm>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using namespace weekend;

POI makePOI(const POIId& id, double latitude, double longitude) {
    POI poi;
    poi.id = id;
    poi.location.latitude = latitude;
    poi.location.longitude = longitude;
    return poi;
}

void check(std::vector<POIId> actual, std::vector<POIId> expected,
           const std::string& testName) {
    std::sort(actual.begin(), actual.end());
    std::sort(expected.begin(), expected.end());
    if (actual != expected) {
        throw std::runtime_error("Failed: " + testName);
    }
}

void checkAgainstScan(const std::vector<POI>& pois, const GeoPoint& center,
                      double radiusMeters, const std::string& testName) {
    AvlSpatialIndex index(pois);
    std::vector<POIId> expected;
    for (const POI& poi : pois) {
        if (geographicDistanceMeters(center, poi.location) <= radiusMeters) {
            expected.push_back(poi.id);
        }
    }
    check(index.searchNearby(center, radiusMeters), expected, testName);
}
} // namespace

int main() {
    const GeoPoint campus{39.10334, 117.16101};
    AvlSpatialIndex empty(std::vector<POI>{});
    check(empty.searchNearby(campus, 3000.0), {}, "empty data");

    const POI near = makePOI("node:1", 39.105, 117.160);
    const POI sameA = makePOI("node:2", campus.latitude, campus.longitude);
    const POI sameB = makePOI("way:2", campus.latitude, campus.longitude);
    const POI east = makePOI("node:3", campus.latitude, 117.250);
    const POI north = makePOI("node:4", 39.200, 117.160);
    const POI bad = makePOI("node:5", 99.0, 117.160);
    AvlSpatialIndex index({near, sameA, sameB, east, north, bad});
    check(index.searchNearby(campus, 3000.0), {"node:1", "node:2", "way:2"}, "nearby");
    check(index.searchNearby(campus, 0.0), {"node:2", "way:2"}, "zero radius");
    check(index.searchNearby(campus, -1.0), {}, "negative radius");
    check(index.searchNearby(campus, std::numeric_limits<double>::quiet_NaN()), {}, "NaN radius");
    const double exactDistance = geographicDistanceMeters(campus, near.location);
    check(index.searchNearby(campus, exactDistance), {"node:1", "node:2", "way:2"}, "boundary");
    check(index.searchNearby(campus, exactDistance - 0.01), {"node:2", "way:2"}, "outside boundary");

    const POI low = makePOI("node:6", 39.090, 117.161);
    const POI mid = makePOI("node:7", 39.100, 117.161);
    const POI high = makePOI("node:8", 39.110, 117.161);
    checkAgainstScan({high, mid, low}, campus, 3000.0, "LL insertion");
    checkAgainstScan({low, mid, high}, campus, 3000.0, "RR insertion");
    checkAgainstScan({high, low, mid}, campus, 3000.0, "LR insertion");
    checkAgainstScan({low, high, mid}, campus, 3000.0, "RL insertion");

    std::vector<POI> many;
    for (int i = 0; i < 3000; ++i) {
        many.push_back(makePOI("test:" + std::to_string(i),
                               39.05 + i * 0.00004, 117.08 + (i % 211) * 0.0008));
    }
    for (double radius : {0.0, 500.0, 3000.0, 6000.0}) {
        checkAgainstScan(many, campus, radius, "sorted latitude dataset");
    }
    std::cout << "AVL nearby tests passed.\n";
}
