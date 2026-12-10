#pragma once
#include "Models.h"
namespace weekend
{
    double geographicDistanceMeters(const GeoPoint& a, const GeoPoint& b);
    TravelCost estimateTravel(const GeoPoint& a, const GeoPoint& b, bool localTravel);
}
