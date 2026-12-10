#include "Travel.h"
#include <cmath>
namespace weekend
{
    constexpr double PI = 3.14159265358979323846;

    double geographicDistanceMeters(const GeoPoint& a, const GeoPoint& b)
    {
        constexpr double R = 6371000.0;
        double lat1 = a.latitude * PI / 180.0;
        double lon1 = a.longitude * PI / 180.0;
        double lat2 = b.latitude * PI / 180.0;
        double lon2 = b.longitude * PI / 180.0;
        double dLat = lat2 - lat1;
        double dLon = lon2 - lon1;
        double sinLat = sin(dLat / 2.0);
        double sinLon = sin(dLon / 2.0);
        return 2 * R * asin(sqrt(sinLat * sinLat + cos(lat1) * cos(lat2) * sinLon * sinLon));
    }

    TravelCost estimateTravel(const GeoPoint& a, const GeoPoint& b, bool localTravel)
    {
        TravelCost res{};
        res.distanceMeters = geographicDistanceMeters(a, b);
        if (res.distanceMeters < 1e-6) {
            res.minutes = 0;
            return res;
        }
        if (localTravel)
        {
            double sp = 4500.0 / 60.0;
            res.minutes = static_cast<int>(std::ceil(res.distanceMeters * 1.3 / sp));
        }
        else
        {
            double sp = 15000.0 / 60.0;
            res.minutes = static_cast<int>(std::ceil(res.distanceMeters / sp)) + 10;
        }
        return res;
    }
}
