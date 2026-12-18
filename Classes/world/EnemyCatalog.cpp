#include "content/Content.h"

#include "RunInternal.h"

namespace core {

const EnemyDef& GetEnemy(const std::string& id) {
  static const EnemyDef enemies[] = {
      {"slime", "史莱姆", 30,
       {{IntentType::kAttack, 6}, {IntentType::kAttack, 8}, {IntentType::kBlock, 5}},
       ""},
      {"thief", "盗贼", 34,
       {{IntentType::kAttack, 5}, {IntentType::kBuff, 2}, {IntentType::kAttack, 7}},
       ""},
      {"mirror", "镜子", 80,
       {{IntentType::kAttack, 6}, {IntentType::kBlock, 6}},
       "mirror"},
  };
  for (const auto& enemy : enemies) {
    if (enemy.id == id) {
      return enemy;
    }
  }

  // EnemyDef 默认有 30 点生命，未知 ID 显式返回零血量的空定义。
  static const EnemyDef unknown{"", "", 0, {}, ""};
  return unknown;
}

std::vector<std::string> EnemyIdsForFloor(int floor) {
  if (floor < 0 || floor >= kLegacyFloorCount) {
    return {};
  }
  if (floor == kLegacyFloorCount - 1) {
    return {"mirror"};
  }
  return {"slime", "thief"};
}

}  // namespace core
