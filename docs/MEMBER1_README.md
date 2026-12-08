# Weekend Explorer — 成员 1：POI 数据管理模块

## 文件归属

```text
include/HashTable.h
include/POIRepository.h
include/DataLoader.h
src/DataLoader.cpp
src/POIRepository.cpp
tests/test_data.cpp
data/tianjin_poi.csv
```

项目根目录还需要全组统一的 `include/Models.h`。本模块不创建、不替换、不修改该公共文件。

## 编译要求

- C++17
- 所有代码位于 `namespace weekend`
- 不依赖在线 API 或在线地图服务

在项目根目录执行（确保已放入全组冻结版 `include/Models.h`）：

```bash
g++ -std=c++17 -Wall -Wextra -pedantic \
    -Iinclude src/DataLoader.cpp src/POIRepository.cpp tests/test_data.cpp \
    -o test_data

./test_data
```

## 公共接口调用示例

```cpp
#include "POIRepository.h"
#include <iostream>

int main() {
    weekend::POIRepository repository;
    repository.loadCSV("data/tianjin_poi.csv");

    // 1. 读取全部 POI
    const auto& pois = repository.all();
    std::cout << "POI 数量：" << pois.size() << '\\n';

    // 2. 按真实 OSM ID 查找
    const weekend::POI* poi = repository.findById("node:274350020");
    if (poi != nullptr) std::cout << poi->name << '\\n';

    // 3. 按名称关键词查找
    for (const auto& id : repository.findByName("喜来登"))
        std::cout << id << '\\n';

    // 4. 按类别查找
    for (const auto& id : repository.findByCategory(
             weekend::POICategory::Restaurant))
        std::cout << id << '\\n';
}
```

## 数据处理规则

1. 根据 CSV 表头建立字段映射，不依赖列的固定位置。
2. 必须有 OSM 类型、OSM ID、名称、纬度和经度列；其他标签和地址列可缺失。
3. 解析 UTF-8 文本、空字段、带引号字段、字段内逗号、双引号转义和引号内换行。
4. 删除缺少类型、ID、名称或无效经纬度的记录。
5. POI ID 使用 `小写OSM类型:OSM对象ID`，例如 `node:274350020`；不同对象类型的相同数字 ID 不冲突。
6. 相同 POI ID 只保留第一条有效记录。
7. 地址优先使用 `addr:full`；缺失时组合城市、区县、街道、门牌号和邮编；仍缺失则为空。
8. 类别映射依据当前 Models.h 的十个枚举值；未命中规则统一为 `Other`。
9. 不推测价格、评分、营业时间等 CSV 中不存在的信息。

## 类别映射概要

- Restaurant：`amenity=restaurant/fast_food/food_court/ice_cream`
- Cafe：`amenity=cafe/internet_cafe` 或 `shop=coffee`
- Bookstore：`shop=books` 或 `amenity=library/public_bookcase`
- Park：`leisure=park/garden/nature_reserve/recreation_ground/common`
- Museum：`tourism=museum/gallery` 或 `amenity=museum`
- HistoricSite：`tourism=archaeological_site/heritage` 或 `amenity=place_of_worship/grave_yard`
- ScenicSpot：`tourism=attraction/viewpoint/artwork`
- Entertainment：主题公园、动物园、影院、剧院、体育场地等娱乐标签
- Shopping：`amenity=marketplace` 或其他非空 `shop` 标签
- Other：未匹配以上规则的标签，包括一般学校、医院、政府机构、酒店等

若同一条记录含多个分类标签，按 DataLoader.cpp 中规则的先后顺序匹配。

## 数据结构与复杂度

### HashTable

- 冲突处理：拉链法，每个桶使用链表存储键值对。
- 字符串哈希：64 位 FNV-1a。
- 扩容：插入后若预计负载因子超过阈值（默认 0.75），桶数扩展至约两倍后的下一个素数，并重新散列所有键。
- 平均查找/插入：期望 O(1)，假设哈希分布较均匀且负载因子受控。
- 最坏查找/插入：O(n)，例如所有键落入同一桶。
- 空间复杂度：O(n + m)，n 为键值对数量，m 为桶数量。

### POIRepository

- `loadCSV`：读取和标准化 O(R)，构建 ID 哈希索引期望 O(N)，类别索引 O(N)；R 为 CSV 记录数，N 为有效 POI 数。
- `all`：O(1) 返回只读 vector 引用。
- `findById`：期望 O(1)，最坏 O(N)。
- `findByName`：O(N × L)，L 为名称/关键词匹配的字符比较成本。
- `findByCategory`：O(K)，K 为该类别结果数；返回结果时需要复制 ID 列表。

## 引用稳定性

加载完成后，规划阶段只读 `all()` 返回的 vector。不要在其他模块持有 `POI*` 或 `POI&` 时再次调用 `loadCSV`；重新加载会替换 vector 并使此前的引用/指针失效。

## 当前上传的天津 CSV 初步检查

- 总记录：8,837。
- OSM 类型：way 5,414；node 3,390；relation 33。
- 当前样本中名称非空、坐标可解析且在全球经纬度范围内的记录：8,837。
- 按 `@type + @id` 检查，重复 ID：0。
- 至少有一个地址字段的记录：188；其余允许地址为空。
- 有约 25 条记录的坐标明显偏离天津常见地理范围。程序不擅自按矩形边界删除这些记录，只执行全球经纬度合法性检查；建议项目组之后用正式天津边界数据核验。

这些统计仅对应本次提供的 `数据.csv`，不代表以后更换数据文件仍保持相同。
