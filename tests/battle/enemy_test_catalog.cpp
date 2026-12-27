#include "Content.h"

namespace core {

const EnemyDef& GetEnemy(const std::string& id) {
  static const EnemyDef attacker{
      "test_attacker", "测试敌人", 30,
      {{IntentType::kAttack, 6}, {IntentType::kBlock, 4}}, ""};
  static const EnemyDef no_pattern{"test_idle", "空意图敌人", 20, {}, ""};
  static const EnemyDef booster{
      "test_booster", "强化测试敌人", 16,
      {{IntentType::kBuff, 2}, {IntentType::kAttack, 3}}, ""};
  static const EnemyDef missing{};
  static const EnemyDef mirror{"mirror", "镜子", 80,
      {{IntentType::kAttack, 6}, {IntentType::kBlock, 6}}, "mirror"};
  if (id == "mirror") return mirror;
  if (id == attacker.id) {
    return attacker;
  }
  if (id == no_pattern.id) {
    return no_pattern;
  }
  if (id == booster.id) {
    return booster;
  }
  return missing;
}

}  // namespace core
