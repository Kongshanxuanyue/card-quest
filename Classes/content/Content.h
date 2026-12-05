#pragma once

// ============================================================================
// 主责：D（内容与界面）
// 范围：数据字段和查询签名跨模块固定；具体数值由 D/B 填写，改字段或签名先提 PR。
// 只给 D 界面用的卡面文字在 ContentInternal.h，不属于共享结构。
// 说明：只读数据表。所有返回引用在程序生命周期内有效，调用方不得修改。
// 敌人数据定义在 world/EnemyCatalog.cpp（主责 B），通过本文件查询。
// ============================================================================

#include <string>
#include <vector>

#include "Types.h"

namespace core {

// ---------------- 数据表 ----------------
// 卡牌 / 遗物 / 角色数据在 Content.cpp；敌人在 world/EnemyCatalog.cpp。

struct CardDef {
  int id = 0;
  std::string name;
  CardType type = CardType::kAttack;
  int cost = 1;
  int damage = 0;       // 每次攻击伤害
  int hits = 1;         // 攻击次数
  int block = 0;        // 获得护盾
  int poison = 0;       // 施加中毒
  int draw = 0;         // 抽牌
  int strength = 0;     // 获得力量
  int vulnerable = 0;   // 施加易伤
  int energy = 0;       // 获得能量
  bool consume_poison = false;  // 消耗目标全部中毒并造成等量伤害
  bool retain_block = false;    // 下回合保留护盾
};

// 遗物归属：-1 表示通用，其余为专属角色的编号
constexpr int kRelicUniversal = -1;

struct RelicDef {
  std::string id;
  std::string name;
  RelicTrigger trigger = RelicTrigger::kBattleStart;
  RelicEffect effect = RelicEffect::kBlockStart;
  int value = 0;
  std::string desc;
  int owner = kRelicUniversal;  // 专属遗物只能被对应角色拿到
};

struct CharacterDef {
  CharacterId id = CharacterId::kWarrior;
  std::string name;
  int max_hp = 50;
  std::vector<int> deck;            // 初始牌组（卡牌编号）
  std::vector<std::string> relics;  // 初始遗物
};

struct EnemyDef {
  std::string id;
  std::string name;
  int hp = 30;
  std::vector<Intent> pattern;  // 意图循环
  std::string ai;               // 特殊 AI："mirror" 表示镜子
};

// ---------------- 查询接口 ----------------
const CardDef& GetCard(int id);
const std::vector<RelicDef>& Relics();
const RelicDef& GetRelic(const std::string& id);
const std::vector<CharacterDef>& Characters();
const CharacterDef& GetCharacter(CharacterId id);
const EnemyDef& GetEnemy(const std::string& id);

// 每一层的候选敌人
std::vector<std::string> EnemyIdsForFloor(int floor);
// 每个角色自己的奖励卡池
std::vector<int> RewardCardIds(CharacterId id);

std::string CharacterName(CharacterId id);

}  // namespace core
