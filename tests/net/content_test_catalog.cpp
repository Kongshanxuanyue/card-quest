#include "content/Content.h"

#include <string>
#include <vector>

// C 模块房间同步测试用的轻量内容桩。
// 只提供 Run / EnemyCatalog 查询所需的角色、卡牌与遗物，
// 不引入 cocos2d-x 与真实 Content.cpp 的 JSON 加载依赖。

namespace core {
namespace {

CardDef MakeCard(int id, const char* name, CardType type, int cost,
                 int damage = 0, int block = 0, int poison = 0, int draw = 0) {
  CardDef card;
  card.id = id;
  card.name = name;
  card.type = type;
  card.cost = cost;
  card.damage = damage;
  card.block = block;
  card.poison = poison;
  card.draw = draw;
  return card;
}

const std::vector<CardDef>& Cards() {
  static const std::vector<CardDef> cards = {
      MakeCard(1, "打击", CardType::kAttack, 1, 6),
      MakeCard(2, "防御", CardType::kSkill, 1, 0, 5),
      MakeCard(3, "重击", CardType::kAttack, 2, 10),
      MakeCard(4, "毒针", CardType::kAttack, 1, 3, 0, 2),
      MakeCard(5, "雾盾", CardType::kSkill, 1, 0, 4),
      MakeCard(6, "催化", CardType::kSkill, 1),
      MakeCard(7, "铁斩", CardType::kAttack, 1, 8),
      MakeCard(8, "格挡", CardType::kSkill, 1, 0, 6),
      MakeCard(9, "连击", CardType::kAttack, 1, 4),
      MakeCard(10, "淬毒", CardType::kSkill, 1, 0, 0, 3),
      MakeCard(11, "毒雾", CardType::kSkill, 1, 0, 5, 2),
      MakeCard(12, "扩散", CardType::kSkill, 1, 0, 0, 0, 2),
  };
  return cards;
}

const RelicDef& MissingRelic() {
  static const RelicDef missing{};
  return missing;
}

}  // namespace

const CardDef& GetCard(int id) {
  for (const auto& card : Cards()) {
    if (card.id == id) return card;
  }
  static const CardDef missing{-1, "未知卡牌"};
  return missing;
}

const std::vector<RelicDef>& Relics() {
  using T = RelicTrigger;
  using E = RelicEffect;
  static const std::vector<RelicDef> relics = {
      {"bronze_clasp", "铜扣", T::kBattleStart, E::kBlockStart, 4, ""},
      {"herb_pouch", "百草囊", T::kBattleStart, E::kDrawStart, 1, ""},
      {"tuning_key", "调钟钥", T::kBattleStart, E::kStrengthStart, 1, "", 0},
      {"dropper", "滴管", T::kCardPlayed, E::kPoisonBonus, 1, "", 1},
      {"mending_kit", "行医匣", T::kBattleEnd, E::kHealAfterBattle, 3, ""},
  };
  return relics;
}

const RelicDef& GetRelic(const std::string& id) {
  for (const auto& relic : Relics()) {
    if (relic.id == id) return relic;
  }
  return MissingRelic();
}

const std::vector<CharacterDef>& Characters() {
  static const std::vector<CharacterDef> roles = {
      {CharacterId::kWarrior, "守钟人", 50, {1, 1, 2, 2, 3}, {"bronze_clasp"}},
      {CharacterId::kPoisoner, "雾药师", 45, {4, 4, 5, 5, 6}, {"herb_pouch"}},
  };
  return roles;
}

const CharacterDef& GetCharacter(CharacterId id) {
  return Characters()[id == CharacterId::kPoisoner ? 1 : 0];
}

std::vector<int> RewardCardIds(CharacterId id) {
  if (id == CharacterId::kPoisoner) return {10, 11, 12};
  return {7, 8, 9};
}

std::string CharacterName(CharacterId id) {
  return GetCharacter(id).name;
}

}  // namespace core
