#include "RunInternal.h"
#include "content/Content.h"

namespace core {

// 单人试玩只提供两种铜钟。B 用这些编号初始化地图，实际两场演练仍由 CardTrial 驱动。
std::vector<std::string> EnemyIdsForFloor(int floor) {
  if (floor < 0 || floor >= kFloorCount) return {};
  return {floor == kFloorCount - 1 ? "practice_final_bell" : "practice_first_bell"};
}

}  // 命名空间 core
