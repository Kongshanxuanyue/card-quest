#include "Battle.h"

#include <algorithm>
#include <cstddef>
#include <limits>
#include <memory>

#include "BattleInternal.h"
#include "Content.h"

namespace core {
namespace {

constexpr std::size_t kOpeningHandSize = 5;
constexpr std::size_t kCardsPerTurn = 5;
constexpr int kEnergyPerTurn = 3;

bool Reject(std::string* error, const char* message) {
  if (error != nullptr) {
    *error = message;
  }
  return false;
}

int AddAmount(int current, int extra) {
  return current + std::min(extra, std::numeric_limits<int>::max() - current);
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
  return deck_.DrawCount();
}

std::size_t Player::DiscardPileCount() const {
  return deck_.DiscardCount();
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
  block_ = 0;
  energy_ = kEnergyPerTurn;
  ended_ = false;
}

void Player::FinishTurn() {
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
  block_ = 0;
  const Intent* action = intent();
  if (action == nullptr) {
    return;
  }

  const int amount = IntentAmount();
  switch (action->type) {
    case IntentType::kAttack:
      // 双人基础规则先攻击席位顺序中第一位存活的玩家。
      for (Player& player : players) {
        if (player.hp() > 0) {
          player.TakeDamage(amount);
          break;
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
    std::size_t opening_hand_size = kOpeningHandSize;
    for (const std::string& relic_id : player.relics()) {
      const RelicDef& relic = GetRelic(relic_id);
      if (relic.trigger == RelicTrigger::kBattleStart &&
          relic.effect == RelicEffect::kDrawStart && relic.value > 0) {
        opening_hand_size += static_cast<std::size_t>(relic.value);
      }
    }

    const std::size_t hand_count = player.hand().size();
    if (hand_count < opening_hand_size) {
      player.DrawToHand(opening_hand_size - hand_count);
    }
    player.BeginTurn();
  }

  if (!impl_->enemy_id.empty()) {
    const EnemyDef& definition = core::GetEnemy(impl_->enemy_id);
    if (definition.id == impl_->enemy_id && definition.hp > 0) {
      impl_->enemy = std::make_unique<Enemy>(definition);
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
  if (card.strength != 0 || card.vulnerable != 0 || card.energy != 0 ||
      card.retain_block) {
    return Reject(error, "这张牌的效果还未实现。");
  }
  if (card.damage < 0 || card.block < 0 || card.draw < 0 || card.poison < 0 ||
      (card.damage == 0 && card.block == 0 && card.draw == 0 &&
       card.poison == 0 && !card.consume_poison) ||
      (card.damage > 0 && card.hits <= 0)) {
    return Reject(error, "卡牌效果数据无效。");
  }

  const int old_hp = impl_->enemy->hp();
  int poison_added = card.poison;
  if (poison_added > 0) {
    for (const std::string& relic_id : player->relics()) {
      const RelicDef& relic = GetRelic(relic_id);
      if (relic.trigger == RelicTrigger::kCardPlayed &&
          relic.effect == RelicEffect::kPoisonBonus && relic.value > 0) {
        poison_added = AddAmount(poison_added, relic.value);
      }
    }
  }

  // 抽牌会追加到手牌末尾，原来的下标仍有效。结算完才弃掉打出的牌。
  if (card.draw > 0) {
    player->DrawToHand(static_cast<std::size_t>(card.draw));
  }
  player->DiscardCard(index);
  player->SpendEnergy(card.cost);
  if (card.damage > 0) {
    for (int hit = 0; hit < card.hits && impl_->enemy->hp() > 0; ++hit) {
      impl_->enemy->TakeDamage(card.damage);
    }
  }
  player->GainBlock(card.block);
  if (card.consume_poison) {
    // 耗毒只消耗出牌前留在敌人身上的层数。新毒在下面叠加。
    impl_->enemy->TakeDamage(impl_->enemy->ConsumePoison());
  }
  if (poison_added > 0 && impl_->enemy->hp() > 0) {
    impl_->enemy->AddPoison(poison_added);
  }
  std::string entry = player->name() + "使出「" + card.name + "」";
  if (old_hp > impl_->enemy->hp()) {
    entry += "，敌人失去 " + std::to_string(old_hp - impl_->enemy->hp()) + " 点生命";
  }
  impl_->log.push_back(entry);
  return true;
}

bool Battle::EndTurn(int player_index, std::string* error) {
  Player* player = GetPlayer(player_index);
  if (!impl_->CanAct(player, error)) {
    return false;
  }
  player->FinishTurn();
  impl_->log.push_back(player->name() + "结束回合");
  for (const Player& teammate : impl_->players) {
    if (teammate.hp() > 0 && !teammate.ended()) {
      return true;
    }
  }

  const int old_hp = impl_->enemy->hp();
  impl_->enemy->TickPoison();
  if (impl_->enemy->hp() < old_hp) {
    impl_->log.push_back("中毒使敌人失去 " +
                         std::to_string(old_hp - impl_->enemy->hp()) + " 点生命");
  }
  if (over()) {
    return true;
  }
  impl_->log.push_back(impl_->enemy->name() + " · " + impl_->enemy->IntentText());
  impl_->enemy->TakeTurn(impl_->players);
  if (!over()) {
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

}  // namespace core
