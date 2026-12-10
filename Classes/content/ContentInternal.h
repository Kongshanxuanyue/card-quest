#pragma once

// ============================================================================
// 主责：D（内容与界面）
// 范围：D 内部头文件，不参与跨模块契约。只有 D 的卡牌界面使用。
// ============================================================================

#include <string>
#include <vector>
#include "Types.h"

namespace core {

struct CardDef;
struct CharacterDef;
constexpr int kDamagePerShieldSpent = 2;
// 扩展效果先用于 D 的试玩。旧牌缺省每层毒追加 1 伤，其余条件效果为零。
struct TrialCardRules {
  int draw_if_poisoned = 0;
  int damage_per_poison = 1;
  int block_per_poison = 0;
  int max_poison_for_block = 0;
  int max_block_for_damage = 0;  // 每消耗一点已有护盾，追加两点伤害。
  int poison_for_energy = 0;     // 凑足这些毒层才扣除，并返还一点能量。
};
CharacterDef TrialCharacter(CharacterId role);
const TrialCardRules& GetTrialCardRules(int id);
std::string CardArtPath(int id);
std::vector<int> TrialRewardOffers(CharacterId role, unsigned seed);
std::vector<int> SelectTrialOffers(CharacterId role, std::vector<int> pool, unsigned seed);
std::string RewardDirectionText(int card_id);
// 牌册按角色列出所有可用牌种，每种只列一次。选人时显示的初始牌组则按实际份数统计。
std::vector<int> CharacterCardIds(CharacterId id);
std::string CardEffectText(const CardDef& card);

// 卡面文字：名称、费用和描述。描述文本由 D 自己维护，不放进 CardDef。
std::string CardText(int id);

}  // core 命名空间
