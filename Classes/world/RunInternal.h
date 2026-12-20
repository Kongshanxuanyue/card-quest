#pragma once

// ============================================================================
// 主责：B（冒险与地图）
// 范围：B 内部头文件，不参与跨模块契约。字段和方法可以自由调整。
// ============================================================================

#include <string>
#include <vector>

#include "Run.h"

namespace core {

constexpr int kStartingCoins = 30;
constexpr int kBattleCoins = 15;
constexpr int kEliteCoins = 30;
constexpr int kRelicReplacementCoins = 40;

// 一局冒险里某个玩家的状态，只给 B 的地图场景用
struct RunPlayer {
  CharacterId id = CharacterId::kWarrior;
  std::string name;
  int hp = 50;
  int max_hp = 50;
  int coins = kStartingCoins;
  int shop_removals = 0;
  std::vector<int> deck;
  std::vector<std::string> relics;
};

// 地图预告与实际发奖共用同一份规则，查询不会改变钱包或随机序列。
struct BattlePayout {
  int coins = 0;
  std::vector<std::string> relic_ids;
};
BattlePayout PreviewPayout(const RunPlayer& player, NodeType type);

namespace tower {
constexpr int quick_sources[] = {1, 2, 4, 5, 6, 9, 14, 15};
constexpr int quick_levels = sizeof(quick_sources) / sizeof(quick_sources[0]);
}  // namespace tower

using TowerMap = std::vector<std::vector<MapNode>>;
constexpr unsigned kTowerVersion = 1;
constexpr unsigned kQuickSeed = 12345;
TowerMap MakeFixedTower();
// level 从 1 开始，recent 只传同类遭遇，按从旧到新排列。
std::vector<std::string> TowerEnemyPool(int level, NodeType type,
                                        const std::vector<std::string>& recent = {});
bool ValidateTower(const TowerMap& map);

// to_index 是 from_floor + 1 层的节点下标，选路和绘制连线共用这个规则。
bool AreMapNodesConnected(const std::vector<std::vector<MapNode>>& map,
                          int from_floor, int from_index, int to_index);

// to_index 是 from_floor + 1 层的节点下标，选路和绘制连线共用这个规则。
bool AreMapNodesConnected(const std::vector<std::vector<MapNode>>& map,
                          int from_floor, int from_index, int to_index);

}  // namespace core
