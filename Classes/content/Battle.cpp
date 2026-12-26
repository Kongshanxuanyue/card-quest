#include "Battle.h"

#include <algorithm>
#include <cstddef>
#include <limits>
#include <memory>

#include "BattleInternal.h"
#include "BattleWire.h"
#include "Content.h"

namespace core {
namespace {

constexpr std::size_t kOpeningHandSize = 5;
constexpr std::size_t kCardsPerTurn = 5;
constexpr int kEnergyPerTurn = 3;
constexpr int kBraceThreshold = 5;

bool Reject(std::string* error, const char* message) {
  if (error != nullptr) {
    *error = message;
  }
  return false;
}

int AddAmount(int current, int extra) {
  return current + std::min(extra, std::numeric_limits<int>::max() - current);
}

// 只记录实际变化。联机时两人可能选同一个角色，靠席位区分。
std::string Actor(const Player& player, std::size_t seat, std::size_t count) {
  if (count == 1) return player.name();
  return (seat == 0 ? "主方·" : "客方·") + player.name();
}

void AppendChange(std::string& text, const char* label, int value) {
  if (value > 0) text += std::string("，") + label + std::to_string(value);
}

void ApplyDamage(int amount, int& block, int& hp) {
  const int absorbed = std::min(block, amount);
  block -= absorbed;
  hp = std::max(0, hp - (amount - absorbed));
}

}  // namespace

Player::Player(const PlayerSetup& setup, unsigned seed)
    : id_(setup.id),
      name_(setup.name),
      hp_(setup.hp),
      max_hp_(setup.max_hp),
      relics_(setup.relics),
      deck_(setup.deck, seed) {}

CharacterId Player::id() const {
  return id_;
}

const std::string& Player::name() const {
  return name_;
}

int Player::hp() const {
  return hp_;
}

int Player::max_hp() const {
  return max_hp_;
}

int Player::block() const {
  return block_;
}

int Player::energy() const {
  return energy_;
}

int Player::strength() const { return strength_; }

bool Player::retaining_block() const { return retaining_block_; }

int Player::RelicValue(RelicTrigger trigger, RelicEffect effect) const {
  int total = 0;
  for (const auto& id : relics_) {
    const auto& relic = GetRelic(id);
    if (relic.trigger == trigger && relic.effect == effect && relic.value > 0) {
      total = AddAmount(total, relic.value);
    }
  }
  return total;
}

void Player::Heal(int amount) {
  if (hp_ > 0 && hp_ < max_hp_) hp_ += std::min(amount, max_hp_ - hp_);
}

bool Player::ended() const {
  return ended_;
}

const std::vector<std::string>& Player::relics() const {
  return relics_;
}

const std::vector<int>& Player::hand() const {
  return hand_;
}

std::size_t Player::DrawPileCount() const {
  if (remote_draw_ >= 0) return static_cast<std::size_t>(remote_draw_);
  return deck_.DrawCount();
}

std::size_t Player::DiscardPileCount() const {
  if (remote_discard_ >= 0) return static_cast<std::size_t>(remote_discard_);
  return deck_.DiscardCount();
}

bool Player::HasPileDetails() const {
  return DrawPileCount() == deck_.DrawCount() && DiscardPileCount() == deck_.DiscardCount();
}

std::vector<int> Player::DrawCards() const { return deck_.DrawCards(); }

std::vector<int> Player::DiscardCards() const { return deck_.DiscardCards(); }

std::vector<int> Player::AllCards() const {
  auto cards = DrawCards();
  const auto discarded = DiscardCards();
  cards.insert(cards.end(), discarded.begin(), discarded.end());
  cards.insert(cards.end(), hand_.begin(), hand_.end());
  std::sort(cards.begin(), cards.end());
  return cards;
}

void Player::DrawToHand(std::size_t count) {
  const std::size_t available = deck_.DrawCount() + deck_.DiscardCount();
  // 先给手牌腾位置，再从抽牌堆移走卡牌。
  hand_.reserve(hand_.size() + std::min(count, available));
  const std::vector<int> drawn = deck_.Draw(count);
  for (int card_id : drawn) {
    hand_.push_back(card_id);
  }
}

void Player::BeginTurn() {
  if (!retaining_block_) block_ = 0;
  retaining_block_ = false;
  energy_ = kEnergyPerTurn;
  ended_ = false;
}

void Player::FinishTurn() {
  // 先结算腕绳，再检查撑钟架的护盾门槛，与遗物排列顺序无关。
  GainBlock(RelicValue(RelicTrigger::kTurnEnd, RelicEffect::kBlockTurnEnd));
  if (block_ >= kBraceThreshold) {
    const int bonus = RelicValue(RelicTrigger::kTurnEnd, RelicEffect::kStrengthIfBlock);
    strength_ = AddAmount(strength_, bonus);
  }
  Heal(RelicValue(RelicTrigger::kTurnEnd, RelicEffect::kHealTurnEnd));
  deck_.DiscardAll(hand_);
  hand_.clear();
  ended_ = true;
}

void Player::DiscardCard(std::size_t hand_index) {
  deck_.Discard(hand_[hand_index]);
  hand_.erase(hand_.begin() + static_cast<std::ptrdiff_t>(hand_index));
}

void Player::SpendEnergy(int cost) {
  energy_ -= cost;
}

void Player::GainBlock(int amount) {
  block_ = AddAmount(block_, amount);
}

void Player::TakeDamage(int amount) {
  ApplyDamage(amount, block_, hp_);
}

Enemy::Enemy(const EnemyDef& definition)
    : name_(definition.name),
      hp_(definition.hp),
      max_hp_(definition.hp),
      mirror_(definition.ai == "mirror"),
      pattern_(definition.pattern) {}

const std::string& Enemy::name() const {
  return name_;
}

int Enemy::hp() const {
  return hp_;
}

int Enemy::max_hp() const {
  return max_hp_;
}

int Enemy::block() const {
  return block_;
}

int Enemy::poison() const {
  return poison_;
}

int Enemy::vulnerable() const { return vulnerable_; }

void Enemy::ReactToCard(CardType type) {
  if (!mirror_) return;
  // 镜子模仿最后一张牌的类型，数值仍取自 B 的行动表。
  const auto wanted = type == CardType::kAttack ? IntentType::kAttack : IntentType::kBlock;
  for (std::size_t i = 0; i < pattern_.size(); ++i) {
    if (pattern_[i].type == wanted) {
      intent_index_ = i;
      return;
    }
  }
}

const Intent* Enemy::intent() const {
  if (pattern_.empty()) {
    return nullptr;
  }
  return &pattern_[intent_index_];
}

int Enemy::IntentAmount() const {
  const Intent* action = intent();
  if (!action) {
    return 0;
  }
  const int amount = std::max(0, action->value);
  return action->type == IntentType::kAttack ? AddAmount(amount, strength_) : amount;
}

std::string Enemy::IntentText() const {
  const Intent* action = intent();
  if (!action) {
    return "待机";
  }
  const std::string value = std::to_string(IntentAmount());
  switch (action->type) {
    case IntentType::kAttack: return "攻击 " + value;
    case IntentType::kBlock: return "护盾 +" + value;
    case IntentType::kBuff: return "力量 +" + value;
  }
  return "待机";
}

std::string Enemy::IntentDisplay(int player_count) const {
  // 只给界面补上攻击范围，联机快照仍用 IntentText() 的原格式。
  const Intent* action = intent();
  if (player_count == 2 && action && action->type == IntentType::kAttack) {
    return "全体" + IntentText();
  }
  return IntentText();
}

void Enemy::TakeDamage(int amount) {
  ApplyDamage(amount, block_, hp_);
}

void Enemy::AddPoison(int amount) {
  poison_ = AddAmount(poison_, amount);
}

int Enemy::ConsumePoison() {
  const int consumed = poison_;
  poison_ = 0;
  return consumed;
}

void Enemy::TickPoison() {
  // 敌人行动前按当前层数直接扣血，再衰减一层。
  if (poison_ > 0) {
    hp_ = std::max(0, hp_ - poison_);
    --poison_;
  }
}

void Enemy::TakeTurn(std::vector<Player>& players) {
  if (vulnerable_ > 0) --vulnerable_;
  block_ = 0;
  const Intent* action = intent();
  if (action == nullptr) {
    return;
  }

  const int amount = IntentAmount();
  switch (action->type) {
    case IntentType::kAttack:
      // [C集成-10] C（刘建韬）：联机人数大于 1 时敌人攻击命中所有存活玩家，
      // 与 README“敌人攻击同时命中所有存活玩家”的规则一致。
      for (Player& player : players) {
        if (player.hp() > 0) {
          player.TakeDamage(amount);
        }
      }
      break;
    case IntentType::kBlock:
      block_ = amount;
      break;
    case IntentType::kBuff:
      strength_ = AddAmount(strength_, amount);
      break;
  }
  intent_index_ = (intent_index_ + 1) % pattern_.size();
}

struct Battle::Impl {
  std::vector<Player> players;
  std::vector<std::string> log;
  std::string enemy_id;
  std::unique_ptr<Enemy> enemy;
  unsigned seed = 0;
  bool started = false;
  bool remote = false;
  int turn = 1;

  void RewardVictory() {
    for (std::size_t i = 0; i < players.size(); ++i) {
      Player& player = players[i];
      const int before = player.hp();
      player.Heal(player.RelicValue(RelicTrigger::kBattleEnd, RelicEffect::kHealAfterBattle));
      if (player.hp() > before) {
        log.push_back(Actor(player, i, players.size()) +
                      "战后恢复 " + std::to_string(player.hp() - before) + " 点生命");
      }
    }
  }

  bool IsOver() const {
    if (!started || !enemy) {
      return false;
    }
    if (enemy->hp() == 0) {
      return true;
    }
    for (const Player& player : players) {
      if (player.hp() > 0) {
        return false;
      }
    }
    return true;
  }

  bool CanAct(const Player* player, std::string* error) const {
    if (remote) return Reject(error, "请将操作发送到主机。");
    if (!started || !enemy) {
      return Reject(error, "战斗尚未准备好。");
    }
    if (IsOver()) {
      return Reject(error, "战斗已经结束。");
    }
    if (player == nullptr || player->hp() <= 0 || player->ended()) {
      return Reject(error, "该玩家当前不能行动。");
    }
    if (error != nullptr) {
      error->clear();
    }
    return true;
  }
};

Battle::Battle() : impl_(std::make_unique<Impl>()) {}

Battle::~Battle() = default;

void Battle::Setup(const std::vector<PlayerSetup>& players,
                   const std::string& enemy_id, unsigned seed) {
  // 契约只接受单机或双人联机。无效人数保留原有战斗状态。
  if (players.empty() || players.size() > 2) {
    return;
  }

  auto next = std::make_unique<Impl>();
  next->enemy_id = enemy_id;
  next->seed = seed;
  next->players.reserve(players.size());

  // 玩家按席位顺序创建。每个席位有自己的牌堆和可复现的种子。
  unsigned player_seed = seed;
  for (const PlayerSetup& setup : players) {
    next->players.emplace_back(setup, player_seed);
    ++player_seed;
  }
  impl_.swap(next);
}

void Battle::Start() {
  if (impl_->started || impl_->players.empty()) {
    return;
  }

  for (Player& player : impl_->players) {
    if (player.hp() <= 0) {
      continue;
    }
    player.BeginTurn();
    const auto start = RelicTrigger::kBattleStart;
    player.GainBlock(player.RelicValue(start, RelicEffect::kBlockStart));
    player.strength_ = player.RelicValue(start, RelicEffect::kStrengthStart);
    const std::size_t opening_hand_size = kOpeningHandSize +
        player.RelicValue(start, RelicEffect::kDrawStart);

    const std::size_t hand_count = player.hand().size();
    if (hand_count < opening_hand_size) {
      player.DrawToHand(opening_hand_size - hand_count);
    }
  }

  if (!impl_->enemy_id.empty()) {
    const EnemyDef& definition = core::GetEnemy(impl_->enemy_id);
    if (definition.id == impl_->enemy_id && definition.hp > 0) {
      // [C集成-10] C（刘建韬）：联机人数加成 1 + 0.9 × (人数 - 1)，双人即 1.9 倍，
      // 单人保持原血量；四舍五入与原版 ScaleMaxHp 一致。
      EnemyDef scaled = definition;
      if (impl_->players.size() > 1) {
        const float factor =
            1.0f + 0.9f * static_cast<float>(impl_->players.size() - 1);
        scaled.hp = std::max(1, static_cast<int>(
            static_cast<float>(definition.hp) * factor + 0.5f));
      }
      impl_->enemy = std::make_unique<Enemy>(scaled);
      impl_->log.push_back("遭遇" + definition.name + "，战斗开始");
    }
  }
  impl_->started = true;
}

int Battle::player_count() const {
  return static_cast<int>(impl_->players.size());
}

Player* Battle::GetPlayer(int index) {
  if (index < 0 || index >= player_count()) {
    return nullptr;
  }
  return &impl_->players[static_cast<std::size_t>(index)];
}

Enemy* Battle::GetEnemy() {
  return impl_->enemy.get();
}

bool Battle::PlayCard(int player_index, int hand_index, std::string* error) {
  Player* player = GetPlayer(player_index);
  if (!impl_->CanAct(player, error)) {
    return false;
  }
  if (hand_index < 0 || static_cast<std::size_t>(hand_index) >= player->hand().size()) {
    return Reject(error, "手牌下标无效。");
  }

  const auto index = static_cast<std::size_t>(hand_index);
  const int card_id = player->hand()[index];
  const CardDef& card = GetCard(card_id);
  if (card_id < 0 || card.id != card_id || card.cost < 0) {
    return Reject(error, "卡牌数据无效。");
  }
  if (card.cost > player->energy()) {
    return Reject(error, "能量不足。");
  }
  const bool has_effect = card.damage || card.block || card.draw || card.poison ||
                          card.consume_poison || card.strength || card.vulnerable ||
                          card.energy || card.retain_block;
  if (card.damage < 0 || card.block < 0 || card.draw < 0 || card.poison < 0 ||
      card.strength < 0 || card.vulnerable < 0 || card.energy < 0 || !has_effect ||
      (card.damage > 0 && card.hits <= 0)) {
    return Reject(error, "卡牌效果数据无效。");
  }

  Enemy& enemy = *impl_->enemy;
  const int old_hp = enemy.hp();
  const int old_shield = enemy.block();
  const int old_poison = enemy.poison();
  const int old_vulnerable = enemy.vulnerable();
  const int old_block = player->block();
  const int old_strength = player->strength();
  const auto hand_size = player->hand().size();
  int poison_added = card.poison;
  if (poison_added > 0) {
    const int bonus = player->RelicValue(RelicTrigger::kCardPlayed, RelicEffect::kPoisonBonus);
    poison_added = AddAmount(poison_added, bonus);
  }

  // 抽牌会追加到手牌末尾，原来的下标仍有效。结算完才弃掉打出的牌。
  if (card.draw > 0) {
    player->DrawToHand(static_cast<std::size_t>(card.draw));
  }
  player->DiscardCard(index);
  player->SpendEnergy(card.cost);
  const int after_cost = player->energy();
  if (card.damage > 0) {
    int damage = card.damage;
    if (card.type == CardType::kAttack) {
      damage = AddAmount(damage, player->strength());
      if (enemy.vulnerable() > 0) damage = AddAmount(damage, damage / 2);
    }
    for (int hit = 0; hit < card.hits && enemy.hp() > 0; ++hit) {
      enemy.TakeDamage(damage);
    }
  }
  player->GainBlock(card.block);
  player->energy_ = AddAmount(player->energy_, card.energy);
  player->strength_ = AddAmount(player->strength_, card.strength);
  if (card.retain_block) player->retaining_block_ = true;
  if (card.consume_poison) {
    // 耗毒只消耗出牌前留在敌人身上的层数。新毒在下面叠加。
    enemy.TakeDamage(enemy.ConsumePoison());
  }
  if (enemy.hp() > 0) {
    enemy.AddPoison(poison_added);
    enemy.vulnerable_ = AddAmount(enemy.vulnerable_, card.vulnerable);
    enemy.ReactToCard(card.type);
  }
  std::string entry = Actor(*player, player_index, player_count()) + "使出「" + card.name + "」";
  // 已打出的牌离开了手牌，所以计算实抽张数时加回这一张。
  AppendChange(entry, "抽牌", static_cast<int>(player->hand().size() + 1 - hand_size));
  AppendChange(entry, "护盾+", player->block() - old_block);
  AppendChange(entry, "回能", player->energy() - after_cost);
  AppendChange(entry, "力量+", player->strength() - old_strength);
  if (card.retain_block) entry += "，留盾";
  if (card.consume_poison) AppendChange(entry, "耗毒", old_poison);
  AppendChange(entry, "敌挡", old_shield - enemy.block());
  AppendChange(entry, "敌失血", old_hp - enemy.hp());
  AppendChange(entry, "施毒", enemy.poison() - (card.consume_poison ? 0 : old_poison));
  AppendChange(entry, "易伤+", enemy.vulnerable() - old_vulnerable);
  impl_->log.push_back(entry);
  if (win()) impl_->RewardVictory();
  return true;
}

bool Battle::EndTurn(int player_index, std::string* error) {
  Player* player = GetPlayer(player_index);
  if (!impl_->CanAct(player, error)) {
    return false;
  }
  const int old_block = player->block();
  const int old_strength = player->strength();
  const int before_heal = player->hp();
  player->FinishTurn();
  std::string entry = Actor(*player, player_index, player_count()) + "结束回合";
  AppendChange(entry, "护盾+", player->block() - old_block);
  AppendChange(entry, "力量+", player->strength() - old_strength);
  AppendChange(entry, "回血", player->hp() - before_heal);
  impl_->log.push_back(entry);
  for (const Player& teammate : impl_->players) {
    if (teammate.hp() > 0 && !teammate.ended()) {
      return true;
    }
  }

  const int old_hp = impl_->enemy->hp();
  impl_->enemy->TickPoison();
  if (impl_->enemy->hp() < old_hp) {
    impl_->log.push_back("中毒使敌人失去 " + std::to_string(old_hp - impl_->enemy->hp()) +
                         " 点生命，剩余 " + std::to_string(impl_->enemy->poison()) + " 层");
  }
  if (over()) {
    if (win()) impl_->RewardVictory();
    return true;
  }
  Enemy& enemy = *impl_->enemy;
  impl_->log.push_back(enemy.name() + " · " + enemy.IntentDisplay(player_count()));
  // 敌人行动后立即比较两人的实际损失。下一轮 BeginTurn 会清空未保留的护盾。
  const bool attacks = enemy.intent() && enemy.intent()->type == IntentType::kAttack;
  int hp[2] = {};
  int shield[2] = {};
  for (int i = 0; i < player_count(); ++i) {
    hp[i] = GetPlayer(i)->hp();
    shield[i] = GetPlayer(i)->block();
  }
  enemy.TakeTurn(impl_->players);
  if (attacks) {
    for (int i = 0; i < player_count(); ++i) {
      if (hp[i] == 0) continue;
      const Player& target = *GetPlayer(i);
      impl_->log.push_back(Actor(target, i, player_count()) + " 格挡 " +
                           std::to_string(shield[i] - target.block()) + "，失血 " +
                           std::to_string(hp[i] - target.hp()));
    }
  }
  if (!over()) {
    ++impl_->turn;
    for (Player& survivor : impl_->players) {
      if (survivor.hp() > 0) {
        survivor.DrawToHand(kCardsPerTurn);
        survivor.BeginTurn();
      }
    }
  }
  return true;
}

bool Battle::over() const {
  return impl_->IsOver();
}

bool Battle::win() const {
  return over() && impl_->enemy->hp() == 0;
}

const std::vector<std::string>& Battle::log() const {
  return impl_->log;
}

int Battle::turn() const {
  return impl_->turn;
}

namespace wire {
using std::string;
using std::vector;

vector<string> Split(const string& text, char delimiter) {
  vector<string> fields;
  std::size_t begin = 0;
  for (std::size_t i = 0; i < text.size(); ++i) {
    if (text[i] == delimiter) {
      fields.push_back(text.substr(begin, i - begin));
      begin = i + 1;
    }
  }
  fields.push_back(text.substr(begin));
  return fields;
}

bool Number(const string& text, int& value) {
  if (text.empty()) return false;
  int n = 0;
  for (char c : text) {
    if (c < '0' || c > '9') return false;
    const int digit = c - '0';
    if (n > (std::numeric_limits<int>::max() - digit) / 10) return false;
    n = 10 * n + digit;
  }
  value = n;
  return true;
}

bool Cards(const string& text, vector<int>& cards) {
  if (text.empty()) return true;
  for (const auto& field : Split(text, ',')) {
    int id = 0;
    if (!Number(field, id) || GetCard(id).id != id) return false;
    cards.push_back(id);
  }
  return true;
}

}  // namespace wire

namespace {
using std::string;
using std::to_string;
using std::vector;
using wire::Number;
using wire::Split;

string PlainText(string text) {
  for (char& c : text) {
    if (c == '|' || c == '@' || c == '~' || c == '\r' || c == '\n') c = ' ';
  }
  return text;
}

bool ReadIntent(const string& text, EnemyDef& enemy) {
  if (text == "待机") return true;
  const auto parts = Split(text, ' ');
  if (parts.size() != 2 || parts[1].empty()) return false;
  Intent action;
  if (parts[0] == "攻击") {
    action.type = IntentType::kAttack;
    if (!Number(parts[1], action.value)) return false;
  } else {
    if (parts[0] != "护盾" && parts[0] != "力量") return false;
    action.type = parts[0] == "护盾" ? IntentType::kBlock : IntentType::kBuff;
    if (parts[1][0] != '+' || !Number(parts[1].substr(1), action.value)) return false;
  }
  enemy.pattern.push_back(action);
  return true;
}

bool ReadValue(const string& field, const string& prefix, int& value) {
  return field.find(prefix) == 0 && Number(field.substr(prefix.size()), value);
}

// 状态沿用原有文本栏。没有增益时仍发送旧格式，旧快照也能直接读取。
string PlayerStatus(const Player& player, int turn) {
  string status = "回合 " + to_string(turn);
  if (player.strength()) status += " 力量 " + to_string(player.strength());
  if (player.retaining_block()) status += " 留盾";
  return status;
}

bool ReadPlayerStatus(string text, int& round, int& strength, bool& retain) {
  if (text.empty()) return true;
  const string suffix = " 留盾";
  const auto pos = text.find(suffix);
  if (pos != string::npos) {
    if (pos + suffix.size() != text.size()) return false;
    retain = true;
    text.erase(pos);
  }
  const auto bonus = text.find(" 力量 ");
  if (bonus != string::npos) {
    if (!ReadValue(text.substr(bonus), " 力量 ", strength)) return false;
    text.erase(bonus);
  }
  return ReadValue(text, "回合 ", round) && round > 0;
}

const string kDrawLog = "客方抽牌堆编号 ";
const string kDiscardLog = "客方弃牌堆编号 ";

string CardList(const vector<int>& cards) {
  string result;
  for (int id : cards) {
    if (!result.empty()) result += ',';
    result += to_string(id);
  }
  return result;
}
}  // namespace

std::string Battle::Serialize() const {
  if (!impl_->started || !impl_->enemy) return {};
  string data;
  for (const Player& p : impl_->players) {
    data += "P|" + PlainText(p.name()) + "|" + to_string(p.hp()) + "|" +
            to_string(p.max_hp()) + "|" + to_string(p.block()) + "|" +
            to_string(p.energy()) + "|" + PlayerStatus(p, turn()) + "|" +
            to_string(p.ended()) + "|" + to_string(p.hp() == 0) + "|";
    for (std::size_t i = 0; i < p.relics().size(); ++i) {
      if (i != 0) data += ',';
      data += p.relics()[i];
    }
    data += "|" + CardList(p.hand());
    data += "|" + to_string(p.DrawPileCount()) + "|" + to_string(p.DiscardPileCount()) + "@";
  }
  const Enemy& enemy = *impl_->enemy;
  data += "E|" + PlainText(enemy.name()) + "|" + to_string(enemy.hp()) + "|" +
          to_string(enemy.max_hp()) + "|" + to_string(enemy.block()) + "|中毒 " +
          to_string(enemy.poison());
  if (enemy.vulnerable()) data += " 易伤 " + to_string(enemy.vulnerable());
  data += "|" + enemy.IntentText() + "@L|";
  // 旧客户端严格解析状态栏。用两条可读的牌堆摘要兼容原有日志格式。
  if (player_count() == 2 && impl_->players[1].HasPileDetails()) {
    const auto& guest = impl_->players[1];
    data += kDrawLog + CardList(guest.DrawCards()) + "~";
    data += kDiscardLog + CardList(guest.DiscardCards()) + "~";
  }
  // 网络层的未完成行最多容纳 64 KiB。给牌堆和其他字段留出空间，
  // 只同步最近的完整日志，主机仍可查看全场记录。
  constexpr std::size_t kHistoryBytes = 16 * 1024;
  std::size_t first = log().size();
  std::size_t bytes = 0;
  while (first > 0 && bytes + log()[first - 1].size() + 1 <= kHistoryBytes) {
    --first;
    bytes += log()[first].size() + 1;
  }
  for (std::size_t i = first; i < log().size(); ++i) data += PlainText(log()[i]) + "~";
  return data + "@R|" + to_string(over()) + "|" + to_string(win());
}

bool Battle::ApplySnapshot(const std::string& snapshot) {
  if (snapshot.find_first_of("\r\n") != string::npos) return false;
  const auto sections = Split(snapshot, '@');
  if (sections.size() != 4 && sections.size() != 5) return false;
  // 在临时对象上校验整条消息，防止半条快照覆盖屏幕。
  auto next = std::make_unique<Impl>();
  const std::size_t count = sections.size() - 3;
  if (impl_->remote && count != impl_->players.size()) return false;
  for (std::size_t i = 0; i < count; ++i) {
    const auto p = Split(sections[i], '|');
    if (p.size() != 13 || p[0] != "P") return false;
    PlayerSetup setup;
    setup.name = p[1];
    if (!Number(p[2], setup.hp) || !Number(p[3], setup.max_hp) ||
        setup.max_hp == 0 || setup.hp > setup.max_hp) return false;
    if (!p[9].empty()) setup.relics = Split(p[9], ',');
    int round = 1;
    next->players.emplace_back(setup, 0);
    Player& player = next->players.back();
    if (!ReadPlayerStatus(p[6], round, player.strength_, player.retaining_block_)) return false;
    if (i > 0 && round != next->turn) return false;
    next->turn = round;
    if (!Number(p[4], player.block_) || !Number(p[5], player.energy_) ||
        (p[7] != "0" && p[7] != "1") || p[8] != to_string(setup.hp == 0) ||
        !wire::Cards(p[10], player.hand_) || !Number(p[11], player.remote_draw_) ||
        !Number(p[12], player.remote_discard_)) return false;
    player.ended_ = p[7] == "1";
  }
  const auto e = Split(sections[count], '|');
  if (e.size() != 7 || e[0] != "E") return false;
  EnemyDef def;
  def.name = e[1];
  int hp = 0;
  if (!Number(e[2], hp) || !Number(e[3], def.hp) || def.hp == 0 ||
      hp > def.hp || !ReadIntent(e[6], def)) return false;
  next->enemy = std::make_unique<Enemy>(def);
  next->enemy->hp_ = hp;
  if (!Number(e[4], next->enemy->block_)) return false;
  const auto bonus = e[5].find(" 易伤 ");
  if (!e[5].empty() && !ReadValue(e[5].substr(0, bonus), "中毒 ", next->enemy->poison_)) return false;
  if (bonus != string::npos &&
      !ReadValue(e[5].substr(bonus), " 易伤 ", next->enemy->vulnerable_)) return false;

  const auto history = Split(sections[count + 1], '|');
  if (history.size() != 2 || history[0] != "L") return false;
  next->log = Split(history[1], '~');
  if (next->log.back().empty()) next->log.pop_back();
  if (count == 2 && !next->log.empty() && next->log[0].find(kDrawLog) == 0) {
    auto& guest = next->players[1];
    if (next->log.size() < 2 || next->log[1].find(kDiscardLog) != 0 ||
        !wire::Cards(next->log[0].substr(kDrawLog.size()), guest.deck_.draw_pile_) ||
        !wire::Cards(next->log[1].substr(kDiscardLog.size()), guest.deck_.discard_pile_) ||
        !guest.HasPileDetails()) return false;
    next->log.erase(next->log.begin(), next->log.begin() + 2);
  }
  // 旧版可以不发摘要。新版只能在日志开头发一对，不能缺一条或重复发送。
  for (const auto& entry : next->log) {
    if (entry.find(kDrawLog) == 0 || entry.find(kDiscardLog) == 0) return false;
  }
  next->started = true;
  next->remote = true;
  const string result = "R|" + to_string(next->IsOver()) + "|" + to_string(hp == 0);
  if (sections.back() != result) return false;
  impl_.swap(next);
  return true;
}

}  // namespace core
