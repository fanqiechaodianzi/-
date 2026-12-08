#include "DataLoader.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <initializer_list>
#include <limits>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace weekend {
namespace detail {
namespace {

std::string trim(const std::string& value) {
    std::size_t first = 0;
    while (first < value.size() &&
           std::isspace(static_cast<unsigned char>(value[first]))) {
        ++first;
    }
    std::size_t last = value.size();
    while (last > first &&
           std::isspace(static_cast<unsigned char>(value[last - 1]))) {
        --last;
    }
    return value.substr(first, last - first);
}

std::string lowerAscii(std::string value) {
    for (char& ch : value) {
        const unsigned char uch = static_cast<unsigned char>(ch);
        ch = static_cast<char>(std::tolower(uch));
    }
    return value;
}

// 读取一条 RFC 4180 风格 CSV 记录，支持双引号、转义双引号、逗号和引号内换行。
bool readCsvRecord(std::istream& input, std::vector<std::string>& fields,
                   std::size_t& physicalLine) {
    fields.clear();
    std::string field;
    bool inQuotes = false;
    bool sawAnyCharacter = false;
    char ch = '\0';

    while (input.get(ch)) {
        sawAnyCharacter = true;
        if (inQuotes) {
            if (ch == '"') {
                if (input.peek() == '"') {
                    input.get(ch); // 双引号转义："" -> "
                    field.push_back('"');
                } else {
                    inQuotes = false;
                }
            } else {
                if (ch == '\n') ++physicalLine;
                field.push_back(ch);
            }
            continue;
        }

        if (ch == ',') {
            fields.push_back(field);
            field.clear();
        } else if (ch == '"') {
            // 允许字段开头存在空白后再出现引号。
            if (trim(field).empty()) {
                field.clear();
                inQuotes = true;
            } else {
                // 非字段起始位置的引号按普通字符保留，避免破坏原始内容。
                field.push_back(ch);
            }
        } else if (ch == '\n') {
            ++physicalLine;
            fields.push_back(field);
            return true;
        } else if (ch == '\r') {
            if (input.peek() == '\n') input.get(ch);
            ++physicalLine;
            fields.push_back(field);
            return true;
        } else {
            field.push_back(ch);
        }
    }

    if (inQuotes) {
        throw std::runtime_error("CSV 存在未闭合的双引号，接近物理行 " +
                                 std::to_string(physicalLine));
    }
    if (!sawAnyCharacter && fields.empty() && field.empty()) return false;
    fields.push_back(field);
    return true;
}

struct ColumnMap {
    std::size_t type = npos;
    std::size_t id = npos;
    std::size_t name = npos;
    std::size_t amenity = npos;
    std::size_t shop = npos;
    std::size_t tourism = npos;
    std::size_t office = npos;
    std::size_t leisure = npos;
    std::size_t fullAddress = npos;
    std::size_t postcode = npos;
    std::size_t city = npos;
    std::size_t district = npos;
    std::size_t street = npos;
    std::size_t houseNumber = npos;
    std::size_t latitude = npos;
    std::size_t longitude = npos;

    static constexpr std::size_t npos = std::numeric_limits<std::size_t>::max();
};

ColumnMap buildColumnMap(const std::vector<std::string>& header) {
    std::unordered_map<std::string, std::size_t> positions;
    for (std::size_t i = 0; i < header.size(); ++i) {
        const std::string key = lowerAscii(trim(header[i]));
        if (!key.empty() && positions.find(key) == positions.end()) {
            positions.emplace(key, i);
        }
    }

    auto findAny = [&positions](std::initializer_list<const char*> names) {
        for (const char* name : names) {
            const auto it = positions.find(name);
            if (it != positions.end()) return it->second;
        }
        return ColumnMap::npos;
    };

    ColumnMap map;
    map.type = findAny({"@type", "type"});
    map.id = findAny({"@id", "id"});
    map.name = findAny({"name"});
    map.amenity = findAny({"amenity"});
    map.shop = findAny({"shop"});
    map.tourism = findAny({"tourism"});
    map.office = findAny({"office"});
    map.leisure = findAny({"leisure"});
    map.fullAddress = findAny({"addr:full"});
    map.postcode = findAny({"addr:postcode"});
    map.city = findAny({"addr:city"});
    map.district = findAny({"addr:district"});
    map.street = findAny({"addr:street"});
    map.houseNumber = findAny({"addr:housenumber"});
    map.latitude = findAny({"@lat", "lat", "latitude"});
    map.longitude = findAny({"@lon", "lon", "longitude"});

    const std::vector<std::pair<std::size_t, std::string>> required = {
        {map.type, "@type/type"}, {map.id, "@id/id"},
        {map.name, "name"}, {map.latitude, "@lat/latitude"},
        {map.longitude, "@lon/longitude"}
    };
    for (const auto& item : required) {
        if (item.first == ColumnMap::npos) {
            throw std::runtime_error("CSV 缺少必要字段：" + item.second);
        }
    }
    return map;
}

const std::string& getField(const std::vector<std::string>& row,
                            std::size_t index) {
    static const std::string empty;
    if (index == ColumnMap::npos || index >= row.size()) return empty;
    return row[index];
}

bool parseCoordinate(const std::string& raw, double& value) {
    const std::string text = trim(raw);
    if (text.empty()) return false;
    try {
        std::size_t consumed = 0;
        value = std::stod(text, &consumed);
        if (consumed != text.size() || !std::isfinite(value)) return false;
        return true;
    } catch (...) {
        return false;
    }
}

std::string buildAddress(const std::vector<std::string>& row,
                         const ColumnMap& columns) {
    const std::string full = trim(getField(row, columns.fullAddress));
    if (!full.empty()) return full;

    // addr:full 缺失时，按城市、区县、街道、门牌号、邮编组合；全部缺失则返回空串。
    const std::size_t addressColumns[] = {
        columns.city, columns.district, columns.street,
        columns.houseNumber, columns.postcode
    };
    std::string address;
    for (std::size_t index : addressColumns) {
        const std::string part = trim(getField(row, index));
        if (part.empty()) continue;
        if (!address.empty()) address += " ";
        address += part;
    }
    return address;
}

bool oneOf(const std::string& value,
           std::initializer_list<const char*> choices) {
    for (const char* choice : choices) {
        if (value == choice) return true;
    }
    return false;
}

POICategory mapCategory(const std::vector<std::string>& row,
                        const ColumnMap& columns) {
    const std::string amenity = lowerAscii(trim(getField(row, columns.amenity)));
    const std::string shop = lowerAscii(trim(getField(row, columns.shop)));
    const std::string tourism = lowerAscii(trim(getField(row, columns.tourism)));
    const std::string leisure = lowerAscii(trim(getField(row, columns.leisure)));
    // office 字段目前没有与 Models.h 类别一一对应的枚举，保留为 Other。

    if (oneOf(amenity, {"restaurant", "fast_food", "food_court", "ice_cream"}))
        return POICategory::Restaurant;

    if (oneOf(amenity, {"cafe", "internet_cafe"}) || shop == "coffee")
        return POICategory::Cafe;

    if (shop == "books" ||
        oneOf(amenity, {"library", "public_bookcase"}))
        return POICategory::Bookstore;

    if (oneOf(leisure, {"park", "garden", "nature_reserve",
                        "recreation_ground", "common"}))
        return POICategory::Park;

    if (tourism == "museum" || tourism == "gallery" || amenity == "museum")
        return POICategory::Museum;

    if (oneOf(tourism, {"archaeological_site", "heritage"}) ||
        oneOf(amenity, {"place_of_worship", "grave_yard"}))
        return POICategory::HistoricSite;

    if (oneOf(tourism, {"attraction", "viewpoint", "artwork"}))
        return POICategory::ScenicSpot;

    if (oneOf(tourism, {"theme_park", "zoo"}) ||
        oneOf(amenity, {"theatre", "cinema", "arts_centre", "nightclub",
                        "bar", "pub", "biergarten", "karaoke_box",
                        "exhibition_centre"}) ||
        oneOf(leisure, {"pitch", "sports_centre", "stadium", "fitness_centre",
                        "golf_course", "sports_hall", "playground",
                        "swimming_pool", "track", "sport", "swimming",
                        "recreation_ground", "bathing_place"}))
        return POICategory::Entertainment;

    if (amenity == "marketplace" || !shop.empty())
        return POICategory::Shopping;

    return POICategory::Other;
}

} // namespace

std::vector<POI> loadPOIsFromCSV(const std::string& filename) {
    std::ifstream input(filename, std::ios::binary);
    if (!input.is_open()) {
        throw std::runtime_error("无法打开 POI CSV 文件：" + filename);
    }

    std::vector<std::string> header;
    std::size_t physicalLine = 1;
    if (!readCsvRecord(input, header, physicalLine)) {
        throw std::runtime_error("POI CSV 文件为空：" + filename);
    }

    // 去除 UTF-8 BOM（若存在）。
    if (!header.empty() && header[0].size() >= 3 &&
        static_cast<unsigned char>(header[0][0]) == 0xEF &&
        static_cast<unsigned char>(header[0][1]) == 0xBB &&
        static_cast<unsigned char>(header[0][2]) == 0xBF) {
        header[0].erase(0, 3);
    }

    const ColumnMap columns = buildColumnMap(header);
    std::vector<POI> pois;
    std::unordered_set<std::string> seenIds;
    std::vector<std::string> row;
    std::size_t recordNumber = 1;

    while (readCsvRecord(input, row, physicalLine)) {
        ++recordNumber;
        if (row.size() == 1 && trim(row[0]).empty()) continue;
        if (row.size() != header.size()) {
            throw std::runtime_error(
                "CSV 字段数量与表头不一致：逻辑记录 " +
                std::to_string(recordNumber) + "，表头 " +
                std::to_string(header.size()) + " 列，当前记录 " +
                std::to_string(row.size()) + " 列");
        }

        const std::string osmType = lowerAscii(trim(getField(row, columns.type)));
        const std::string osmId = trim(getField(row, columns.id));
        const std::string name = trim(getField(row, columns.name));
        if (osmType.empty() || osmId.empty() || name.empty()) continue;

        double latitude = 0.0;
        double longitude = 0.0;
        if (!parseCoordinate(getField(row, columns.latitude), latitude) ||
            !parseCoordinate(getField(row, columns.longitude), longitude)) {
            continue;
        }
        if (latitude < -90.0 || latitude > 90.0 ||
            longitude < -180.0 || longitude > 180.0) {
            continue;
        }

        const std::string poiId = osmType + ":" + osmId;
        // 同一 OSM 类型与 ID 只保留第一条有效记录，避免重复索引。
        if (!seenIds.insert(poiId).second) continue;

        POI poi;
        poi.id = poiId;
        poi.name = name;
        poi.category = mapCategory(row, columns);
        poi.location.latitude = latitude;
        poi.location.longitude = longitude;
        poi.address = buildAddress(row, columns);
        pois.push_back(std::move(poi));
    }

    return pois;
}

} // namespace detail
} // namespace weekend
