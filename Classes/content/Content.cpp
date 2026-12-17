#include "Content.h"

#include <algorithm>
#include <vector>

#include "ContentInternal.h"
#include "json/document.h"
#include "platform/CCFileUtils.h"
#include "base/ccMacros.h"

namespace core {
namespace {

// 这些条件效果用于图鉴描述，不能只按基础伤害或护盾结算。
struct ExtraEffects {
  int draw_if_poisoned = 0;
  int damage_per_poison = 1;
  int block_per_poison = 0;
  int max_poison_for_block = 0;
  int max_block_for_damage = 0;
  int poison_for_energy = 0;
};

struct CardEntry {
  CardDef card;
  CharacterId owner = CharacterId::kWarrior;
  int starter = 0;
  bool reward = false;
  ExtraEffects rules;
};

// 起始牌、战后奖励和图鉴标签共用相同的判断，避免拿到无法完整结算的牌。
bool CanPlay(const CardEntry& entry) {
  const auto& card = entry.card;
  const auto& rules = entry.rules;
  return !card.strength && !card.vulnerable && !card.energy && !card.retain_block &&
         !rules.draw_if_poisoned && rules.damage_per_poison == 1 &&
         !rules.max_poison_for_block && !rules.max_block_for_damage && !rules.poison_for_energy;
}

// 读可选字段时，缺省就沿用结构体里的默认值。字段存在但类型错误，则让整行校验失败。
bool ReadOptionalBool(const rapidjson::Value& row, const char* key, bool& value) {
  if (!row.HasMember(key)) return true;
  if (!row[key].IsBool()) return false;
  value = row[key].GetBool();
  return true;
}

bool ReadOptionalInt(const rapidjson::Value& row, const char* key, int minimum, int& value) {
  if (!row.HasMember(key)) return true;
  const auto& field = row[key];
  if (!field.IsInt() || field.GetInt() < minimum) return false;
  value = field.GetInt();
  return true;
}

// 把 cards.json 读成可查询的卡牌表。一行就是一种牌，任何一行有误时返回空表，以免开局使用残缺的牌组。
std::vector<CardEntry> LoadCards() {
  auto files = cocos2d::FileUtils::getInstance();
  if (!files->isFileExist("cards/cards.json")) {
    CCLOG("Missing card data: cards/cards.json");
    return {};
  }
  const auto text = files->getStringFromFile("cards/cards.json");
  rapidjson::Document doc;
  doc.Parse(text.c_str());
  if (doc.HasParseError() || !doc.IsArray()) {
    CCLOG("Invalid card data: cards/cards.json");
    return {};
  }

  std::vector<CardEntry> cards;
  for (const auto& row : doc.GetArray()) {
    CardEntry entry;
    auto& card = entry.card;
    if (!row.IsObject() || !row.HasMember("id") || !row["id"].IsInt() ||
        row["id"].GetInt() <= 0 || !row.HasMember("name") || !row["name"].IsString() ||
        !row.HasMember("type") || !row["type"].IsString() ||
        !row.HasMember("cost") || !row["cost"].IsInt() || row["cost"].GetInt() < 0 ||
        !ReadOptionalInt(row, "damage", 0, card.damage) ||
        !ReadOptionalInt(row, "hits", 1, card.hits) ||
        !ReadOptionalInt(row, "block", 0, card.block) ||
        !ReadOptionalInt(row, "poison", 0, card.poison) ||
        !ReadOptionalInt(row, "strength", 0, card.strength) ||
        !ReadOptionalInt(row, "draw", 0, card.draw) ||
        !ReadOptionalInt(row, "energy", 0, card.energy) ||
        !ReadOptionalInt(row, "vulnerable", 0, card.vulnerable) ||
        !ReadOptionalInt(row, "starter", 0, entry.starter) ||
        !ReadOptionalBool(row, "reward", entry.reward) ||
        !ReadOptionalInt(row, "draw_if_poisoned", 0, entry.rules.draw_if_poisoned) ||
        !ReadOptionalInt(row, "damage_per_poison", 1, entry.rules.damage_per_poison) ||
        !ReadOptionalInt(row, "block_per_poison", 0, entry.rules.block_per_poison) ||
        !ReadOptionalInt(row, "max_poison_for_block", 0, entry.rules.max_poison_for_block) ||
        !ReadOptionalInt(row, "max_block_for_damage", 0, entry.rules.max_block_for_damage) ||
        !ReadOptionalInt(row, "poison_for_energy", 1, entry.rules.poison_for_energy) ||
        !ReadOptionalBool(row, "retain_block", card.retain_block) ||
        !ReadOptionalBool(row, "consume_poison", card.consume_poison)) {
      CCLOG("Invalid card record in cards/cards.json");
      return {};
    }
    card.id = row["id"].GetInt();
    card.name = row["name"].GetString();
    const std::string type = row["type"].GetString();
    if (row.HasMember("owner")) {
      if (!row["owner"].IsString()) return {};
      const std::string owner = row["owner"].GetString();
      if (owner == "herbalist") entry.owner = CharacterId::kPoisoner;
      else if (owner != "warden") return {};
    }
    // 同一编号只能对应一种牌，否则按编号查询时，卡图、名称和效果可能对不上。
    if (card.name.empty() || (type != "attack" && type != "skill") ||
        ((entry.rules.block_per_poison > 0) != (entry.rules.max_poison_for_block > 0)) ||
        (card.consume_poison && entry.rules.block_per_poison > 0) ||
        (entry.rules.poison_for_energy > 0 && (card.consume_poison || entry.rules.block_per_poison > 0)) ||
        (entry.rules.damage_per_poison != 1 && !card.consume_poison) ||
        !(card.damage || card.block || card.poison || card.draw || card.strength ||
          card.energy || card.vulnerable || card.retain_block || card.consume_poison) ||
        std::any_of(cards.begin(), cards.end(),
        [&card](const CardEntry& other) { return other.card.id == card.id; })) {
      CCLOG("Unsupported card, empty effect or duplicate card ID: %d", card.id);
      return {};
    }
    card.type = type == "attack" ? CardType::kAttack : CardType::kSkill;
    card.cost = row["cost"].GetInt();
    cards.push_back(entry);
  }
  return cards;
}

// 第一次查询时读入并保存卡牌表，后续菜单和战斗都引用这份数据。
const std::vector<CardEntry>& Entries() {
  static const auto cards = LoadCards();
  return cards;
}

const CardEntry* FindEntry(int id) {
  for (const auto& entry : Entries()) {
    if (entry.card.id == id) return &entry;
  }
  return nullptr;
}

}  // 匿名命名空间

const CardDef& GetCard(int id) {
  static const CardDef missing{-1, "未知卡牌"};
  const auto* entry = FindEntry(id);
  return entry ? entry->card : missing;
}

bool IsPlayableCard(int id) {
  const auto* entry = FindEntry(id);
  return entry && CanPlay(*entry);
}

std::string CardArtPath(int id) {
  return "cards/" + std::to_string(id) + ".jpg";
}

std::vector<int> CharacterCardIds(CharacterId id) {
  std::vector<int> ids;
  for (const auto& entry : Entries()) {
    if (entry.owner == id) ids.push_back(entry.card.id);
  }
  return ids;
}

std::vector<int> RewardCardIds(CharacterId id) {
  std::vector<int> ids;
  for (const auto& entry : Entries()) {
    if (entry.owner == id && entry.reward && CanPlay(entry)) ids.push_back(entry.card.id);
  }
  return ids;
}

std::string RewardDirectionText(int id) {
  const auto& card = GetCard(id);
  if (card.hits > 1) return "连击";
  if (card.damage && card.block) return "攻防";
  if (card.consume_poison) return "引爆";
  if (card.poison) return "叠毒";
  if (card.block) return "防守";
  return card.draw ? "抽牌" : "攻击";
}

const std::vector<CharacterDef>& Characters() {
  static const auto characters = [] {
    std::vector<CharacterDef> result{{CharacterId::kWarrior, "守钟人"}, {CharacterId::kPoisoner, "雾药师"}};
    for (auto& character : result) {
      for (const auto& entry : Entries()) {
        if (entry.owner == character.id && entry.starter && CanPlay(entry)) {
          character.deck.insert(character.deck.end(), entry.starter, entry.card.id);
        }
      }
    }
    return result;
  }();
  return characters;
}

const std::vector<RelicDef>& AllRelics() {
  constexpr int kBraceThreshold = 5;
  using T = RelicTrigger;
  using E = RelicEffect;
  // 末列限制角色，省略时两个角色都能拿到。
  static const std::vector<RelicDef> relics = {
      {"bronze_clasp", "铜扣", T::kBattleStart, E::kBlockStart, 4, "开战时获得 4 点护盾。"},
      {"herb_pouch", "百草囊", T::kBattleStart, E::kDrawStart, 1, "开战时多抽 1 张牌。"},
      {"tuning_key", "调钟钥", T::kBattleStart, E::kStrengthStart, 1, "开战时获得 1 点力量。", 0},
      {"wrist_wrap", "腕绳", T::kTurnEnd, E::kBlockTurnEnd, 2, "回合结束时获得 2 点护盾。"},
      {"brace", "撑钟架", T::kTurnEnd, E::kStrengthIfBlock, 1, "回合末至少有 " + std::to_string(kBraceThreshold) + " 盾时，获得 1 点力量。", 0},
      {"dew_cup", "露盏", T::kTurnEnd, E::kHealTurnEnd, 1, "回合结束时回复 1 点生命。"},
      {"dropper", "滴管", T::kCardPlayed, E::kPoisonBonus, 1, "打出施毒牌时额外施加 1 层中毒。", 1},
      {"mending_kit", "行医匣", T::kBattleEnd, E::kHealAfterBattle, 3, "战斗胜利后回复 3 点生命。"}};
  return relics;
}

// Run 按角色从此表抽取遗物。触发时机和效果要同时匹配战斗中的处理分支。
const std::vector<RelicDef>& Relics() {
  static const auto drops = [] {
    std::vector<RelicDef> result;
    for (const auto& relic : AllRelics()) {
      if ((relic.trigger == RelicTrigger::kBattleStart && relic.effect == RelicEffect::kDrawStart) ||
          (relic.trigger == RelicTrigger::kCardPlayed && relic.effect == RelicEffect::kPoisonBonus)) {
        result.push_back(relic);
      }
    }
    return result;
  }();
  return drops;
}

const RelicDef& GetRelic(const std::string& id) {
  static const RelicDef missing{};
  for (const auto& relic : AllRelics()) {
    if (relic.id == id) return relic;
  }
  return missing;
}

const CharacterDef& GetCharacter(CharacterId id) {
  return Characters()[id == CharacterId::kPoisoner ? 1 : 0];
}

std::string CharacterName(CharacterId id) {
  return GetCharacter(id).name;
}

// 一张牌可同时拥有多个效果，按结算顺序拼出说明。
std::string CardEffectText(const CardDef& card) {
  const auto* entry = FindEntry(card.id);
  if (!entry) return "卡牌数据不可用";
  std::string text;
  if (card.damage > 0) {
    if (card.hits > 1) text = std::to_string(card.hits) + " 连击，每击 ";
    else text = "造成 ";
    text += std::to_string(card.damage) + " 点伤害。";
  }
  if (card.block > 0) text += "获得 " + std::to_string(card.block) + " 点护盾。";
  if (card.poison > 0) text += "施加 " + std::to_string(card.poison) + " 层中毒。";
  if (card.draw > 0) text += "抽 " + std::to_string(card.draw) + " 张牌。";
  if (card.energy > 0) text += "获得 " + std::to_string(card.energy) + " 点能量。";
  if (card.vulnerable > 0) text += "施加 " + std::to_string(card.vulnerable) + " 层易伤。";
  if (card.strength > 0) text += "力量 +" + std::to_string(card.strength) + "，每击增伤。";
  if (card.retain_block) text += "下回合保留剩余护盾。";
  const auto& rules = entry->rules;
  if (rules.max_block_for_damage) text += "花至多" + std::to_string(rules.max_block_for_damage) +
      " 盾，每盾追加 2 点伤害。";
  if (rules.poison_for_energy) text += "满" + std::to_string(rules.poison_for_energy) + "毒时，扣" +
      std::to_string(rules.poison_for_energy) + "毒返1能量。";
  if (rules.draw_if_poisoned) text += "原有毒则抽" + std::to_string(rules.draw_if_poisoned) + "张。";
  if (card.consume_poison) text += "耗尽毒层，每层追加 " + std::to_string(rules.damage_per_poison) + " 点伤害。";
  if (rules.block_per_poison) text += "花至多" + std::to_string(rules.max_poison_for_block) +
      "毒，每层再得" + std::to_string(rules.block_per_poison) + "盾。";
  return text;
}

}  // core 命名空间
