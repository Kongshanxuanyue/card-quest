#include "Content.h"

#include <set>
#include <vector>

#include "ContentInternal.h"
#include "json/document.h"
#include "platform/CCFileUtils.h"
#include "base/ccMacros.h"

namespace core {
namespace {

struct CardEntry {
  CardDef card;
  CharacterId owner = CharacterId::kWarrior;
  int starter = 0;
  bool reward = false;

  // 图鉴中的条件效果。
  int draw_if_poisoned = 0;
  int damage_per_poison = 1;
  int block_per_poison = 0;
  int max_poison_for_block = 0;
  int max_block_for_damage = 0;
  int poison_for_energy = 0;
};

// 战斗无法完整结算的牌只进图鉴。
bool CanPlay(const CardEntry& entry) {
  const auto& card = entry.card;
  if (card.strength || card.vulnerable || card.energy || card.retain_block) return false;
  if (entry.draw_if_poisoned || entry.damage_per_poison != 1) return false;
  if (entry.max_poison_for_block || entry.max_block_for_damage || entry.poison_for_energy) return false;
  return true;
}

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

  if (!ReadInt(row, "draw_if_poisoned", entry.draw_if_poisoned)) return false;
  if (!ReadInt(row, "damage_per_poison", entry.damage_per_poison, 1)) return false;
  if (!ReadInt(row, "block_per_poison", entry.block_per_poison)) return false;
  if (!ReadInt(row, "max_poison_for_block", entry.max_poison_for_block)) return false;
  if (!ReadInt(row, "max_block_for_damage", entry.max_block_for_damage)) return false;
  if (!ReadInt(row, "poison_for_energy", entry.poison_for_energy, 1)) return false;
  return true;
}

bool ValidEffects(const CardEntry& entry) {
  const auto& card = entry.card;
  // 换盾需要同时填写每层盾值和消耗上限，同一层毒不能重复消耗。
  const bool poison_shield = entry.block_per_poison > 0;
  if (poison_shield != (entry.max_poison_for_block > 0)) return false;
  if (poison_shield && card.consume_poison) return false;
  if (entry.poison_for_energy && (card.consume_poison || poison_shield)) return false;
  if (entry.damage_per_poison != 1 && !card.consume_poison) return false;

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
  return ReadEffects(row, entry) && ValidEffects(entry);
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
    if (entry.owner != id || !CanPlay(entry)) continue;
    for (int i = 0; i < entry.starter; ++i) role.deck.push_back(entry.card.id);
  }
  return role;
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

// 图鉴直接读取卡表中的初始份数和奖励标记。
std::string CardSourceText(int id) {
  const auto* entry = FindEntry(id);
  if (!entry || !CanPlay(*entry)) return "仅图鉴";
  if (entry->starter == 0) return entry->reward ? "战后奖励" : "仅图鉴";
  auto text = "初始 × " + std::to_string(entry->starter);
  if (entry->reward) text += "  ·  奖励";
  return text;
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
  static const std::vector<CharacterDef> roles = {
      BuildCharacter(CharacterId::kWarrior, "守钟人"),
      BuildCharacter(CharacterId::kPoisoner, "雾药师")};
  return roles;
}

const std::vector<RelicDef>& AllRelics() {
  using T = RelicTrigger;
  using E = RelicEffect;
  // 末列限制角色，省略时两个角色都能拿到。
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

// 图鉴和掉落共用这条规则，触发时机和效果要同时匹配。
bool IsDropRelic(const RelicDef& relic) {
  if (relic.trigger == RelicTrigger::kBattleStart) return relic.effect == RelicEffect::kDrawStart;
  if (relic.trigger == RelicTrigger::kCardPlayed) return relic.effect == RelicEffect::kPoisonBonus;
  return false;
}

static std::vector<RelicDef> BuildDrops() {
  std::vector<RelicDef> drops;
  for (const auto& relic : AllRelics()) {
    if (IsDropRelic(relic)) drops.push_back(relic);
  }
  return drops;
}

const std::vector<RelicDef>& Relics() {
  static const auto drops = BuildDrops();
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
  if (entry->max_block_for_damage) text += "花至多" + std::to_string(entry->max_block_for_damage) +
      " 盾，每盾追加 2 点伤害。";
  if (entry->poison_for_energy) text += "满" + std::to_string(entry->poison_for_energy) + "毒时，扣" +
      std::to_string(entry->poison_for_energy) + "毒返1能量。";
  if (entry->draw_if_poisoned) text += "原有毒则抽" + std::to_string(entry->draw_if_poisoned) + "张。";
  if (card.consume_poison) text += "耗尽毒层，每层追加 " + std::to_string(entry->damage_per_poison) + " 点伤害。";
  if (entry->block_per_poison) text += "花至多" + std::to_string(entry->max_poison_for_block) +
      "毒，每层再得" + std::to_string(entry->block_per_poison) + "盾。";
  return text;
}

}  // core 命名空间
