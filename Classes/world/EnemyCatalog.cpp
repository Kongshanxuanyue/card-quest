#include "content/Content.h"

#include <algorithm>

#include "RunInternal.h"

namespace core {
namespace {
struct Encounter {
  NodeType type;
  int first;
  int last;  // 精英只在列出的两个楼层出现。
  EnemyDef enemy;
};

using I = IntentType;
const Encounter catalog[] = {
    {NodeType::kBattle, 1, 5, {"slime", "史莱姆", 30,
        {{I::kAttack, 6}, {I::kAttack, 8}, {I::kBlock, 5}}, ""}},
    {NodeType::kBattle, 1, 8, {"thief", "盗贼", 34,
        {{I::kAttack, 5}, {I::kBuff, 2}, {I::kAttack, 7}}, ""}},
    {NodeType::kBattle, 1, 5, {"lantern", "纸灯灵", 24,
        {{I::kBlock, 4}, {I::kAttack, 10}, {I::kAttack, 4}}, ""}},
    {NodeType::kBattle, 3, 8, {"watchman", "巡夜卒", 38,
        {{I::kBlock, 8}, {I::kAttack, 8}, {I::kAttack, 6}}, ""}},
    {NodeType::kBattle, 6, 10, {"rust_doll", "锈甲偶", 44,
        {{I::kBlock, 10}, {I::kBuff, 2}, {I::kAttack, 10}}, ""}},
    {NodeType::kBattle, 8, 13, {"silent_actor", "失声伶", 40,
        {{I::kAttack, 11}, {I::kAttack, 5}, {I::kBlock, 6}}, ""}},
    {NodeType::kBattle, 10, 13, {"chain_beast", "断链兽", 48,
        {{I::kAttack, 6}, {I::kBuff, 3}, {I::kAttack, 9}}, ""}},
    {room::kElite, 5, 7, {"bronze_guard", "铜面门神", 54,
        {{I::kBlock, 12}, {I::kAttack, 13}, {I::kAttack, 7}}, ""}},
    {room::kElite, 7, 10, {"bell_envoy", "催钟使", 60,
        {{I::kBuff, 3}, {I::kAttack, 8}, {I::kAttack, 8}}, ""}},
    {room::kElite, 10, 12, {"jailer", "锁塔狱卒", 68,
        {{I::kAttack, 14}, {I::kBlock, 10}, {I::kAttack, 10}}, ""}},
    {NodeType::kBoss, 15, 15, {"mirror", "镜子", 80,
        {{I::kAttack, 6}, {I::kBlock, 6}}, "mirror"}},
    {NodeType::kBoss, 15, 15, {"bell_lord", "逆鸣钟魁", 110,
        {{I::kBlock, 12}, {I::kAttack, 16}, {I::kBuff, 3}, {I::kAttack, 9}}, ""}},
};
}  // namespace

const EnemyDef& GetEnemy(const std::string& id) {
  for (const auto& entry : catalog) {
    if (entry.enemy.id == id) return entry.enemy;
  }
  static const EnemyDef unknown{"", "", 0, {}, ""};
  return unknown;
}

std::vector<std::string> TowerEnemyPool(int level, NodeType type,
                                        const std::vector<std::string>& recent) {
  std::vector<std::string> pool;
  for (const auto& entry : catalog) {
    if (entry.type != type) continue;
    const bool eligible = type == room::kElite
        ? level == entry.first || level == entry.last
        : level >= entry.first && level <= entry.last;
    if (eligible) pool.push_back(entry.enemy.id);
  }
  // 优先排除最近一次，剩下唯一候选时不再排除更早的一次。
  if (type != NodeType::kBoss) {
    for (size_t n = 0; n < 2 && n < recent.size() && pool.size() > 1; ++n) {
      const auto& id = recent[recent.size() - 1 - n];
      pool.erase(std::remove(pool.begin(), pool.end(), id), pool.end());
    }
  }
  return pool;
}

// V1 四层 MAP 的生成和解析仍共用旧候选表。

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
