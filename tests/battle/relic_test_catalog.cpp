#include "Content.h"

namespace core {

const RelicDef& GetRelic(const std::string& id) {
  using Trigger = RelicTrigger;
  using Effect = RelicEffect;
  static const std::vector<RelicDef> relics = {
      {"tuning_key", "调钟钥", Trigger::kBattleStart, Effect::kStrengthStart, 1, ""},
      {"brace", "撑钟架", Trigger::kTurnEnd, Effect::kStrengthIfBlock, 1, ""},
      {"wrist_wrap", "腕绳", Trigger::kTurnEnd, Effect::kBlockTurnEnd, 2, ""},
      {"dew_cup", "露盏", Trigger::kTurnEnd, Effect::kHealTurnEnd, 1, ""},
      {"mending_kit", "行医匣", Trigger::kBattleEnd, Effect::kHealAfterBattle, 3, ""},
      {"herb_pouch", "百草囊", Trigger::kBattleStart, Effect::kDrawStart, 1,
       "开战时多抽 1 张牌。"},
      {"bronze_clasp", "铜扣", Trigger::kBattleStart, Effect::kBlockStart, 4,
       "开战时获得 4 点护盾。"},
      {"dropper", "滴管", Trigger::kCardPlayed, Effect::kPoisonBonus, 1, ""},
      {"bonus_two", "测试遗物", Trigger::kBattleStart, Effect::kDrawStart, 2, ""},
      {"wrong_trigger", "测试遗物", Trigger::kTurnEnd, Effect::kDrawStart, 3, ""},
      {"negative_draw", "测试遗物", Trigger::kBattleStart, Effect::kDrawStart, -2, ""}};
  for (const RelicDef& relic : relics) {
    if (relic.id == id) {
      return relic;
    }
  }
  static const RelicDef missing{};
  return missing;
}

}  // namespace core
