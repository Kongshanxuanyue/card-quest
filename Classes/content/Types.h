#pragma once

// ============================================================================
// 主责：A（战斗与卡牌）
// 范围：跨模块共享类型；枚举和 PlayerSetup 字段固定，修改先提 PR。
// 说明：只放跨模块共享的枚举与结构体，不放任何实现。
// ============================================================================

#include <string>
#include <vector>

namespace core {

// 卡牌类型
enum class CardType { kAttack, kSkill };

// 角色：基础版只保留战士与毒师
enum class CharacterId { kWarrior, kPoisoner };

// 共享结构：Run 交给 Battle 的初始数据（A/B 共用，字段固定）
struct PlayerSetup {
  CharacterId id = CharacterId::kWarrior;
  std::string name;
  int hp = 50;
  int max_hp = 50;
  std::vector<int> deck;
  std::vector<std::string> relics;
};

// 遗物触发时机
enum class RelicTrigger { kBattleStart, kCardPlayed, kTurnEnd, kBattleEnd };

// 遗物效果种类
enum class RelicEffect {
  kBlockStart,       // 战斗开始获得护盾
  kStrengthStart,    // 战斗开始获得力量
  kDrawStart,        // 战斗开始多抽牌
  kBlockTurnEnd,     // 回合结束获得护盾
  kStrengthIfBlock,  // 回合结束护盾达标获得力量
  kHealTurnEnd,      // 回合结束回复生命
  kPoisonBonus,      // 施加中毒额外加层
  kHealAfterBattle   // 战斗胜利后回复生命
};

// 敌人意图
enum class IntentType { kAttack, kBlock, kBuff };
struct Intent {
  IntentType type = IntentType::kAttack;
  int value = 0;
};

// 地图节点：基础版只有普通战斗与首领
enum class NodeType { kBattle, kBoss };

}  // namespace core
