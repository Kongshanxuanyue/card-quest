#include "Content.h"

#include <algorithm>
#include <vector>

#include "ContentInternal.h"
#include "json/document.h"
#include "platform/CCFileUtils.h"
#include "base/ccMacros.h"

namespace core {
namespace {

// 一条记录对应一种牌。card 描述出牌效果，owner、starter 和 reward 决定谁能用、开局带几张、战后能否选到。
struct CardEntry {
  CardDef card;
  CharacterId owner = CharacterId::kWarrior;
  int starter = 0;
  bool reward = false;
};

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
  const auto text = cocos2d::FileUtils::getInstance()->getStringFromFile("cards/cards.json");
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
        row["id"].GetInt() < 0 || !row.HasMember("name") || !row["name"].IsString() ||
        !row.HasMember("type") || !row["type"].IsString() ||
        !row.HasMember("cost") || !row["cost"].IsInt() || row["cost"].GetInt() < 0 ||
        !ReadOptionalInt(row, "damage", 0, card.damage) ||
        !ReadOptionalInt(row, "hits", 1, card.hits) ||
        !ReadOptionalInt(row, "block", 0, card.block) ||
        !ReadOptionalInt(row, "poison", 0, card.poison) ||
        !ReadOptionalInt(row, "strength", 0, card.strength) ||
        !ReadOptionalInt(row, "draw", 0, card.draw) ||
        !ReadOptionalInt(row, "starter", 0, entry.starter) ||
        !ReadOptionalBool(row, "reward", entry.reward) ||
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
    if ((type != "attack" && type != "skill") ||
        !(card.damage || card.block || card.poison || card.draw || card.strength ||
          card.retain_block || card.consume_poison) || std::any_of(cards.begin(), cards.end(),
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

}  // 匿名命名空间

const CardDef& GetCard(int id) {
  const auto& cards = Entries();
  // 找不到编号时返回占位卡。界面可以显示“未知卡牌”，并根据负编号禁用出牌。
  static const CardDef missing = [] {
    CardDef card;
    card.id = -1;
    card.name = "未知卡牌";
    return card;
  }();
  const auto found = std::find_if(cards.begin(), cards.end(),
      [id](const CardEntry& entry) { return entry.card.id == id; });
  return found == cards.end() ? missing : found->card;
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
    if (entry.owner == id && entry.reward) ids.push_back(entry.card.id);
  }
  return ids;
}

// 按 starter 展开角色的起始牌组。例如钟锤击的 starter 为 4，就在守钟人的牌组里放入四个相同编号。
const std::vector<CharacterDef>& Characters() {
  static const auto characters = [] {
    std::vector<CharacterDef> result(2);
    result[0].name = "守钟人";
    result[1].id = CharacterId::kPoisoner;
    result[1].name = "雾药师";
    for (auto& character : result) {
      for (const auto& entry : Entries()) {
        if (entry.owner == character.id) {
          character.deck.insert(character.deck.end(), entry.starter, entry.card.id);
        }
      }
    }
    return result;
  }();
  return characters;
}

const std::vector<RelicDef>& Relics() {
  using T = RelicTrigger;
  using E = RelicEffect;
  // 每行依次是编号、显示名、触发时机、效果、数值、说明和可选的角色限制。战斗根据时机和效果执行，界面读取名称和说明。
  static const std::vector<RelicDef> relics = {
      {"bronze_clasp", "铜扣", T::kBattleStart, E::kBlockStart, 4, "开战时获得 4 点护盾。"},
      {"herb_pouch", "百草囊", T::kBattleStart, E::kDrawStart, 1, "开战时多抽 1 张牌。"},
      {"tuning_key", "调钟钥", T::kBattleStart, E::kStrengthStart, 1, "开战时获得 1 点力量。", 0},
      {"wrist_wrap", "腕绳", T::kTurnEnd, E::kBlockTurnEnd, 2, "回合结束时获得 2 点护盾。"},
      {"brace", "撑钟架", T::kTurnEnd, E::kStrengthIfBlock, 1, "回合结束时护盾达标，获得 1 点力量。", 0},
      {"dew_cup", "露盏", T::kTurnEnd, E::kHealTurnEnd, 1, "回合结束时回复 1 点生命。"},
      {"dropper", "滴管", T::kCardPlayed, E::kPoisonBonus, 1, "打出施毒牌时额外施加 1 层中毒。", 1},
      {"mending_kit", "行医匣", T::kBattleEnd, E::kHealAfterBattle, 3, "战斗胜利后回复 3 点生命。"}};
  return relics;
}

const RelicDef& GetRelic(const std::string& id) {
  static const RelicDef missing{};
  const auto& relics = Relics();
  const auto it = std::find_if(relics.begin(), relics.end(),
                               [&id](const RelicDef& relic) { return relic.id == id; });
  return it == relics.end() ? missing : *it;
}

const CharacterDef& GetCharacter(CharacterId id) {
  return Characters()[id == CharacterId::kPoisoner ? 1 : 0];
}

std::string CharacterName(CharacterId id) {
  return GetCharacter(id).name;
}

// 用同一张牌的数值拼出效果说明。一张牌可以同时有伤害和护盾，两个效果都要显示在手牌、牌册和奖励页。
std::string CardEffectText(const CardDef& card) {
  if (card.id < 0) return "卡牌数据不可用";
  std::string text;
  if (card.damage > 0) {
    if (card.hits > 1) text = std::to_string(card.hits) + " 连击，每击 ";
    else text = "造成 ";
    text += std::to_string(card.damage) + " 点伤害。";
  }
  if (card.block > 0) text += "获得 " + std::to_string(card.block) + " 点护盾。";
  if (card.poison > 0) text += "施加 " + std::to_string(card.poison) + " 层中毒。";
  if (card.draw > 0) text += "抽 " + std::to_string(card.draw) + " 张牌。";
  if (card.strength > 0) text += "力量 +" + std::to_string(card.strength) + "，每击增伤。";
  if (card.retain_block) text += "下回合保留剩余护盾。";
  if (card.consume_poison) text += "耗尽毒层，每层追加 1 点伤害。";
  return text;
}

std::string CardText(int id) {
  const auto& card = GetCard(id);
  return card.name + " · " + std::to_string(card.cost) + " 费\n" + CardEffectText(card);
}

}  // core 命名空间
