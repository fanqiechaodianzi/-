#include "DataLoader.h"
#include "HashTable.h"
#include "POIRepository.h"

#include <cassert>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace {

std::string csvEscape(const std::string& value) {
    if (value.find_first_of(",\"\r\n") == std::string::npos) return value;
    std::string escaped = "\"";
    for (char ch : value) {
        if (ch == '"') escaped += "\"\"";
        else escaped += ch;
    }
    escaped += "\"";
    return escaped;
}

void writeRow(std::ofstream& out, const std::vector<std::string>& fields) {
    for (std::size_t i = 0; i < fields.size(); ++i) {
        if (i) out << ',';
        out << csvEscape(fields[i]);
    }
    out << "\r\n";
}

std::vector<std::string> makeRow(const std::string& type,
                                 const std::string& id,
                                 const std::string& name,
                                 const std::string& amenity,
                                 const std::string& shop,
                                 const std::string& tourism,
                                 const std::string& fullAddress,
                                 const std::string& city,
                                 const std::string& district,
                                 const std::string& street,
                                 const std::string& houseNumber,
                                 const std::string& lat,
                                 const std::string& lon) {
    // 与用户提供的真实 CSV 表头保持相同的 16 列顺序。
    return {type, id, name, amenity, shop, tourism, "", "", fullAddress,
            "", city, district, street, houseNumber, lat, lon};
}

void testRepositoryAndCsv() {
    const std::string filename = "weekend_explorer_member1_test.csv";
    {
        std::ofstream out(filename, std::ios::binary);
        assert(out.is_open());
        out << "\xEF\xBB\xBF";
        writeRow(out, {"@type", "@id", "name", "amenity", "shop", "tourism",
                       "office", "leisure", "addr:full", "addr:postcode",
                       "addr:city", "addr:district", "addr:street",
                       "addr:housenumber", "@lat", "@lon"});
        writeRow(out, makeRow("node", "1001", "天津美食", "restaurant", "", "",
                              "", "天津市", "和平区", "南京路", "10号",
                              "39.1000", "117.2000"));
        writeRow(out, makeRow("node", "1002", "书店,咖啡角", "", "books", "",
                              "", "", "", "", "", "39.1100", "117.2100"));
        writeRow(out, makeRow("node", "1003", "大型商场", "", "mall", "",
                              "", "", "", "", "", "39.1200", "117.2200"));
        writeRow(out, makeRow("way", "1001", "城市博物馆", "", "", "museum",
                              "天津博物馆", "", "", "", "", "39.1300", "117.2300"));
        // 重复 OSM ID：保留第一条有效记录。
        writeRow(out, makeRow("node", "1001", "重复记录不应覆盖", "restaurant", "", "",
                              "", "", "", "", "", "39.1001", "117.2001"));
        // 非法纬度：应被过滤。
        writeRow(out, makeRow("node", "1004", "坐标错误", "restaurant", "", "",
                              "", "", "", "", "", "91", "117.2"));
        // 缺少名称：应被过滤。
        writeRow(out, makeRow("node", "1005", "", "restaurant", "", "",
                              "", "", "", "", "", "39.1", "117.2"));
    }

    weekend::POIRepository repository;
    repository.loadCSV(filename);

    assert(repository.all().size() == 4);
    assert(repository.findById("node:1001") != nullptr);
    assert(repository.findById("node:1001")->name == "天津美食");
    assert(repository.findById("node:1001")->address == "天津市 和平区 南京路 10号");
    assert(repository.findById("node:1002") != nullptr);
    assert(repository.findById("node:1002")->name == "书店,咖啡角");
    assert(repository.findById("node:1002")->category == weekend::POICategory::Bookstore);
    assert(repository.findById("node:1003") != nullptr);
    assert(repository.findById("node:1003")->address.empty());
    assert(repository.findById("way:1001") != nullptr); // type 不同，ID 不冲突。
    assert(repository.findById("missing:999") == nullptr);

    const auto chineseMatches = repository.findByName("咖啡角");
    assert(chineseMatches.size() == 1 && chineseMatches.front() == "node:1002");
    const auto asciiMatches = repository.findByName("museum");
    assert(asciiMatches.empty()); // 名称检索不搜索 tourism 标签。

    assert(repository.findByCategory(weekend::POICategory::Restaurant).size() == 1);
    assert(repository.findByCategory(weekend::POICategory::Bookstore).size() == 1);
    assert(repository.findByCategory(weekend::POICategory::Shopping).size() == 1);
    assert(repository.findByCategory(weekend::POICategory::Museum).size() == 1);

    std::remove(filename.c_str());
}

void testHashCollision() {
    // 只有一个桶且暂不触发扩容，所有键必然发生冲突，验证拉链法。
    weekend::HashTable<std::string, int> table(1, 100.0);
    assert(table.insert("alpha", 1));
    assert(table.insert("beta", 2));
    assert(table.insert("gamma", 3));
    assert(!table.insert("beta", 99));
    assert(table.size() == 3);
    assert(table.find("alpha") && *table.find("alpha") == 1);
    assert(table.find("beta") && *table.find("beta") == 2);
    assert(table.find("gamma") && *table.find("gamma") == 3);
    assert(table.find("missing") == nullptr);
}

void testHashExpansion() {
    weekend::HashTable<std::string, int> table(2, 0.75);
    const std::size_t originalBucketCount = table.bucketCount();
    for (int i = 0; i < 200; ++i) {
        assert(table.insert("poi:" + std::to_string(i), i));
    }
    assert(table.bucketCount() > originalBucketCount);
    assert(table.size() == 200);
    for (int i = 0; i < 200; ++i) {
        const int* value = table.find("poi:" + std::to_string(i));
        assert(value != nullptr && *value == i);
    }
}

} // namespace

int main() {
    testRepositoryAndCsv();
    testHashCollision();
    testHashExpansion();
    std::cout << "All member-1 data module tests passed.\n";
    return 0;
}
