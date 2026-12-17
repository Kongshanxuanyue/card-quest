#pragma once

// ============================================================================
// 主责：B（冒险与地图）
// 范围：B 内部头文件，不参与跨模块契约。字段和方法可以自由调整。
// ============================================================================

#include <string>
#include <vector>

#include "Run.h"

namespace core {

// 一局冒险里某个玩家的状态，只给 B 的地图场景用
struct RunPlayer {
  CharacterId id = CharacterId::kWarrior;
  std::string name;
  int hp = 50;
  int max_hp = 50;
  std::vector<int> deck;
  std::vector<std::string> relics;
};

// 基础版：4 层小章节（3 层普通 + 1 层首领）
const int kFloorCount = 4;

// to_index 是 from_floor + 1 层的节点下标，选路和绘制连线共用这个规则。
bool AreMapNodesConnected(const std::vector<std::vector<MapNode>>& map,
                          int from_floor, int from_index, int to_index);

}  // namespace core
