#include "Content.h"

#include <set>
#include <vector>

#include "ContentInternal.h"
#include "json/document.h"
#include "platform/CCFileUtils.h"
#include "base/ccMacros.h"

namespace core {
namespace {

const CardDef kMissingCard{-1, "未知卡牌"};

struct CardEntry {
  CardDef card;
  CharacterId owner = CharacterId::kWarrior;
  int starter = 0;
  bool reward = false;
};

// 字段缺省时保留默认值，有值时必须校验类型。
bool ReadBool(const rapidjson::Value& row, const char* key, bool& value) {
  if (!row.HasMember(key)) return true;
  if (!row[key].IsBool()) return false;
  value = row[key].GetBool();
  return true;
}

bool ReadInt(const rapidjson::Value& row, const char* key, int& value, int minimum = 0) {
  if (!row.HasMember(key)) return true;
  const auto& field = row[key];
  if (!field.IsInt() || field.GetInt() < minimum) return false;
  value = field.GetInt();
  return true;
}

bool ReadEffects(const rapidjson::Value& row, CardEntry& entry) {
  auto& card = entry.card;
  if (!ReadInt(row, "damage", card.damage)) return false;
  if (!ReadInt(row, "hits", card.hits, 1)) return false;
  if (!ReadInt(row, "block", card.block)) return false;
  if (!ReadInt(row, "poison", card.poison)) return false;
  if (!ReadInt(row, "draw", card.draw)) return false;
  if (!ReadInt(row, "strength", card.strength)) return false;
  if (!ReadInt(row, "energy", card.energy)) return false;
  if (!ReadInt(row, "vulnerable", card.vulnerable)) return false;
  if (!ReadBool(row, "retain_block", card.retain_block)) return false;
  if (!ReadBool(row, "consume_poison", card.consume_poison)) return false;
  return true;
}

bool ValidEffects(const CardDef& card) {
  // 至少有一个基础效果。
  if (card.damage || card.block || card.poison || card.draw) return true;
  if (card.strength || card.energy || card.vulnerable) return true;
  return card.retain_block || card.consume_poison;
}

bool ReadCard(const rapidjson::Value& row, CardEntry& entry) {
  if (!row.IsObject()) return false;
  auto& card = entry.card;
  if (!row.HasMember("id") || !ReadInt(row, "id", card.id, 1)) return false;
  if (!row.HasMember("cost") || !ReadInt(row, "cost", card.cost)) return false;
  if (!row.HasMember("name") || !row["name"].IsString()) return false;
  card.name = row["name"].GetString();
  if (card.name.empty()) return false;

  if (!row.HasMember("type") || !row["type"].IsString()) return false;
  const std::string type = row["type"].GetString();
  if (type == "attack") card.type = CardType::kAttack;
  else if (type == "skill") card.type = CardType::kSkill;
  else return false;

  if (row.HasMember("owner")) {
    if (!row["owner"].IsString()) return false;
    const std::string owner = row["owner"].GetString();
    if (owner == "herbalist") entry.owner = CharacterId::kPoisoner;
    else if (owner != "warden") return false;
  }

  if (!ReadInt(row, "starter", entry.starter)) return false;
  if (!ReadBool(row, "reward", entry.reward)) return false;
  return ReadEffects(row, entry) && ValidEffects(card);
}

std::vector<CardEntry> LoadCards() {
  auto files = cocos2d::FileUtils::getInstance();
  const char* path = "cards/cards.json";
  if (!files->isFileExist(path)) {
    CCLOG("Missing card data: %s", path);
    return {};
  }
  rapidjson::Document doc;
  doc.Parse(files->getStringFromFile(path).c_str());
  if (doc.HasParseError() || !doc.IsArray()) {
    CCLOG("Invalid card data: %s", path);
    return {};
  }

  std::vector<CardEntry> cards;
  std::set<int> ids;
  for (const auto& row : doc.GetArray()) {
    CardEntry entry;
    if (!ReadCard(row, entry) || ids.count(entry.card.id)) {
      CCLOG("Invalid or duplicate card at row %d", static_cast<int>(cards.size()) + 1);
      return {};
    }
    ids.insert(entry.card.id);
    cards.push_back(entry);
  }
  return cards;
}

// 首次查询时加载，菜单和战斗共用同一份表。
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

CharacterDef BuildCharacter(CharacterId id, const std::string& name) {
  CharacterDef role{id, name};
  for (const auto& entry : Entries()) {
    if (entry.owner != id) continue;
    for (int i = 0; i < entry.starter; ++i) role.deck.push_back(entry.card.id);
  }
  return role;
}
}  // 匿名命名空间

const CardDef& GetCard(int id) {
  const auto* entry = FindEntry(id);
  return entry ? entry->card : kMissingCard;
}

bool IsPlayableCard(int id) {
  return GetCard(id).id > 0;
}

// B 的房间界面传给 D 的是标题。完整匹配牌名，避免把烈性催化认成催化。
const CardDef* FindShopCard(const std::string& title) {
  for (const auto& entry : Entries()) {
    const auto& name = entry.card.name;
    if (title == name || title.rfind(name + " · ", 0) == 0 ||
        title.find("「" + name + "」") != std::string::npos) {
      return &entry.card;
    }
  }
  return nullptr;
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
    if (entry.owner == id && entry.reward) ids.push_back(entry.card.id);
  }
  return ids;
}

// 图鉴直接读取卡表中的初始份数和奖励标记。
std::string CardSourceText(int id) {
  const auto* entry = FindEntry(id);
  if (!entry) return "未知卡牌";
  if (entry->starter == 0) return entry->reward ? "战后奖励 · 雾市 · 旧书摊" : "特殊卡牌";
  auto text = "初始 × " + std::to_string(entry->starter);
  if (entry->reward) text += "  ·  奖励";
  return text;
}

std::string RewardDirectionText(int id) {
  const auto& card = GetCard(id);
  if (card.retain_block) return "留盾";
  if (card.strength) return "力量";
  if (card.vulnerable) return "易伤";
  if (card.energy > card.cost) return "增加能量";
  if (card.energy) return "返还能量";
  if (card.hits > 1) return "连击 ×" + std::to_string(card.hits);
  if (card.block && card.draw) return "加盾抽牌";
  if (card.damage && card.block) return "攻防";
  if (card.consume_poison) return "催化";
  if (card.poison && card.draw) return "施毒抽牌";
  if (card.poison && card.block) return "施毒加盾";
  if (card.poison && card.damage) return "攻击施毒";
  if (card.poison) return "叠毒";
  if (card.block) return "防守";
  return card.draw ? "抽牌" : "攻击";
}

const std::vector<CharacterDef>& Characters() {
  static const std::vector<CharacterDef> roles = {
      BuildCharacter(CharacterId::kWarrior, "守钟人"),
      BuildCharacter(CharacterId::kPoisoner, "雾药师")};
  return roles;
}

const std::vector<RelicDef>& Relics() {
  using T = RelicTrigger;
  using E = RelicEffect;
  // 末列为专属角色，省略时通用。Run 按角色抽取，Battle 按时机触发。
  static const std::vector<RelicDef> relics = {
      {"bronze_clasp", "铜扣", T::kBattleStart, E::kBlockStart, 4, "开战时获得 4 点护盾。"},
      {"herb_pouch", "百草囊", T::kBattleStart, E::kDrawStart, 1, "开战时多抽 1 张牌。"},
      {"tuning_key", "调钟钥", T::kBattleStart, E::kStrengthStart, 1, "开战时获得 1 点力量。", 0},
      {"wrist_wrap", "腕绳", T::kTurnEnd, E::kBlockTurnEnd, 2, "回合结束时获得 2 点护盾。"},
      {"brace", "撑钟架", T::kTurnEnd, E::kStrengthIfBlock, 1, "回合末至少有 5 盾时，获得 1 点力量。", 0},
      {"dew_cup", "露盏", T::kTurnEnd, E::kHealTurnEnd, 1, "回合结束时回复 1 点生命。"},
      {"dropper", "滴管", T::kCardPlayed, E::kPoisonBonus, 1, "打出施毒牌时额外施加 1 层中毒。", 1},
      {"mending_kit", "行医匣", T::kBattleEnd, E::kHealAfterBattle, 3, "战斗胜利后回复 3 点生命。"}};
  return relics;
}

const RelicDef& GetRelic(const std::string& id) {
  static const RelicDef missing{};
  for (const auto& relic : Relics()) {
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
  if (!FindEntry(card.id)) return "卡牌数据不可用";
  std::string text;
  if (card.draw > 0) text += "抽 " + std::to_string(card.draw) + " 张牌。";
  if (card.damage > 0) {
    const auto damage = std::to_string(card.damage);
    if (card.hits > 1) text += "连击 " + std::to_string(card.hits) + " 次，每击 " + damage + " 点。";
    else text += "造成 " + damage + " 点伤害。";
  }
  if (card.block > 0) text += "获得 " + std::to_string(card.block) + " 点护盾。";
  if (card.energy > 0) {
    text += card.energy > card.cost ? "获得 " : "返还 ";
    text += std::to_string(card.energy) + " 点能量。";
  }
  if (card.strength > 0) text += "力量 +" + std::to_string(card.strength) + "，本场攻击每击增伤。";
  if (card.retain_block) text += "剩余护盾保留至下回合。";
  if (card.consume_poison) text += "耗尽毒层，每层追加 1 点伤害，可被盾挡。";
  if (card.poison > 0) text += "施加 " + std::to_string(card.poison) + " 层中毒。";
  if (card.vulnerable > 0) text += "易伤 " + std::to_string(card.vulnerable) + " 层，后续攻击增伤 50%。";
  return text;
}

}  // core 命名空间
