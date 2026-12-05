#pragma once

// ============================================================================
// 主责：B（冒险与地图）
// 范围：B 内部头文件，不参与跨模块契约。字段和方法可以自由调整。
// ============================================================================

#include <string>
#include <vector>

#include "content/Types.h"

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

}  // namespace core
