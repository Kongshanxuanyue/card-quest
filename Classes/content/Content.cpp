#include "Content.h"

#include <algorithm>
#include <random>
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
  bool trial_reward = false;
  int art_id = -1;
  int trial_replaces = -1;
  TrialCardRules rules;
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
        row["id"].GetInt() < 0 || !row.HasMember("name") || !row["name"].IsString() ||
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
        !ReadOptionalBool(row, "trial_reward", entry.trial_reward) ||
        !ReadOptionalInt(row, "art_id", 0, entry.art_id) ||
        !ReadOptionalInt(row, "draw_if_poisoned", 0, entry.rules.draw_if_poisoned) ||
        !ReadOptionalInt(row, "damage_per_poison", 1, entry.rules.damage_per_poison) ||
        !ReadOptionalInt(row, "block_per_poison", 0, entry.rules.block_per_poison) ||
        !ReadOptionalInt(row, "max_poison_for_block", 0, entry.rules.max_poison_for_block) ||
        !ReadOptionalInt(row, "trial_replaces", 0, entry.trial_replaces) ||
        !ReadOptionalInt(row, "max_block_for_damage", 0, entry.rules.max_block_for_damage) ||
        !ReadOptionalInt(row, "poison_for_energy", 1, entry.rules.poison_for_energy) ||
        !ReadOptionalBool(row, "retain_block", card.retain_block) ||
        !ReadOptionalBool(row, "consume_poison", card.consume_poison)) {
      CCLOG("Invalid card record in cards/cards.json");
      return {};
    }
    card.id = row["id"].GetInt();
    if (entry.art_id < 0) entry.art_id = card.id;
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
  const auto& cards = Entries();
  const auto it = std::find_if(cards.begin(), cards.end(),
      [id](const CardEntry& entry) { return entry.card.id == id; });
  return it == cards.end() ? nullptr : &*it;
}

enum class RewardStyle { Poison, Burst, Guard, Other };

RewardStyle StyleOf(const CardDef& card) {
  if (card.consume_poison) return RewardStyle::Burst;
  if (card.poison > 0) return RewardStyle::Poison;
  if (card.block > 0) return RewardStyle::Guard;
  return RewardStyle::Other;
}

}  // 匿名命名空间

const CardDef& GetCard(int id) {
  // 找不到编号时返回占位卡。界面可以显示“未知卡牌”，并根据负编号禁用出牌。
  static const CardDef missing = [] {
    CardDef card;
    card.id = -1;
    card.name = "未知卡牌";
    return card;
  }();
  const auto* entry = FindEntry(id);
  return entry ? entry->card : missing;
}

const TrialCardRules& GetTrialCardRules(int id) {
  static const TrialCardRules defaults;
  const auto* entry = FindEntry(id);
  return entry ? entry->rules : defaults;
}

std::string CardArtPath(int id) {
  const auto* entry = FindEntry(id);
  return "cards/" + std::to_string(entry ? entry->art_id : id) + ".jpg";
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

std::string RewardDirectionText(int id) {
  const auto& card = GetCard(id);
  if (card.hits > 1) return "连击";
  if (card.retain_block) return "留盾";
  if (card.strength > 0) return "力量";
  if (card.damage > 0 && card.block > 0) return "攻防";
  switch (StyleOf(card)) {
    case RewardStyle::Poison: return "叠毒";
    case RewardStyle::Burst: return "引爆";
    case RewardStyle::Guard: return "防守";
    default: return card.draw ? "抽牌" : "辅助";
  }
}

// 先用同一个种子洗牌，每类取第一张即为可复现的抽选。缺类别时再用未选中的牌补位。
std::vector<int> SelectTrialOffers(CharacterId role, std::vector<int> pool, unsigned seed) {
  std::mt19937 rng(seed);
  std::shuffle(pool.begin(), pool.end(), rng);
  std::vector<int> offers;
  if (role == CharacterId::kPoisoner) {
    for (auto style : {RewardStyle::Poison, RewardStyle::Burst, RewardStyle::Guard}) {
      const auto it = std::find_if(pool.begin(), pool.end(), [style](int id) {
        return StyleOf(GetCard(id)) == style;
      });
      if (it != pool.end()) offers.push_back(*it);
    }
  }
  for (int id : pool) {
    if (offers.size() == 3) break;
    if (std::find(offers.begin(), offers.end(), id) == offers.end()) offers.push_back(id);
  }
  // 雾药师按方向挑牌后，再用本局随机数打乱展示位置。守钟人的候选已按洗牌顺序取出。
  if (role == CharacterId::kPoisoner) std::shuffle(offers.begin(), offers.end(), rng);
  return offers;
}

std::vector<int> TrialRewardOffers(CharacterId role, unsigned seed) {
  std::vector<int> pool;
  for (const auto& entry : Entries()) {
    if (entry.owner == role && (entry.reward || entry.trial_reward)) pool.push_back(entry.card.id);
  }
  return SelectTrialOffers(role, std::move(pool), seed);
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

// 试玩用招牌牌替换一张基础牌。正式角色表继续供 A/B 使用，遗物教学也能复现原来的起手。
CharacterDef TrialCharacter(CharacterId role) {
  auto result = GetCharacter(role);
  for (const auto& entry : Entries()) {
    if (entry.owner != role || entry.trial_replaces < 0) continue;
    auto slot = std::find(result.deck.begin(), result.deck.end(), entry.trial_replaces);
    if (slot != result.deck.end()) *slot = entry.card.id;
  }
  return result;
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
  if (card.energy > 0) text += "获得 " + std::to_string(card.energy) + " 点能量。";
  if (card.vulnerable > 0) text += "施加 " + std::to_string(card.vulnerable) + " 层易伤。";
  if (card.strength > 0) text += "力量 +" + std::to_string(card.strength) + "，每击增伤。";
  if (card.retain_block) text += "下回合保留剩余护盾。";
  const auto& rules = GetTrialCardRules(card.id);
  if (rules.max_block_for_damage) text += "花至多" + std::to_string(rules.max_block_for_damage) +
      "盾，每盾追加" + std::to_string(kDamagePerShieldSpent) + "伤。";
  if (rules.poison_for_energy) text += "满" + std::to_string(rules.poison_for_energy) + "毒时，扣" +
      std::to_string(rules.poison_for_energy) + "毒返1能量。";
  if (rules.draw_if_poisoned) text += "原有毒则抽" + std::to_string(rules.draw_if_poisoned) + "张。";
  if (card.consume_poison) text += "耗尽毒层，每层追加" + std::to_string(rules.damage_per_poison) + "伤害。";
  if (rules.block_per_poison) text += "花至多" + std::to_string(rules.max_poison_for_block) +
      "毒，每层再得" + std::to_string(rules.block_per_poison) + "盾。";
  return text;
}

std::string CardText(int id) {
  const auto& card = GetCard(id);
  return card.name + " · " + std::to_string(card.cost) + " 费\n" + CardEffectText(card);
}

}  // core 命名空间
