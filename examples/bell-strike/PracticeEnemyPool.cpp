#include "RunInternal.h"
#include "CardTrial.h"
#include "content/Content.h"

namespace core {

// 单人试玩只提供两种铜钟。B 用这些编号初始化地图，实际两场演练仍由 CardTrial 驱动。
std::vector<std::string> EnemyIdsForFloor(int floor) {
  if (floor < 0 || floor >= kFloorCount) return {};
  return {TrialBell(floor == kFloorCount - 1).id};
}

const EnemyDef& GetEnemy(const std::string& id) {
  for (bool final_bell : {false, true}) {
    const auto& bell = TrialBell(final_bell);
    if (id == bell.id) return bell;
  }
  static const EnemyDef missing{};
  return missing;
}

}  // 命名空间 core
