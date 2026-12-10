#include "Battle.h"

#include <algorithm>
#include <cstddef>
#include <memory>

#include "BattleInternal.h"
#include "Content.h"

namespace core {
namespace {

constexpr std::size_t kOpeningHandSize = 5;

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

const std::vector<std::string>& Player::relics() const {
  return relics_;
}

const std::vector<int>& Player::hand() const {
  return hand_;
}

std::size_t Player::DrawPileCount() const {
  return deck_.DrawCount();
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

const Intent* Enemy::intent() const {
  if (pattern_.empty()) {
    return nullptr;
  }
  return &pattern_.front();
}

struct Battle::Impl {
  std::vector<Player> players;
  std::string enemy_id;
  std::unique_ptr<Enemy> enemy;
  unsigned seed = 0;
  bool started = false;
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
  }

  if (!impl_->enemy_id.empty()) {
    const EnemyDef& definition = core::GetEnemy(impl_->enemy_id);
    if (definition.id == impl_->enemy_id) {
      impl_->enemy = std::make_unique<Enemy>(definition);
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

}  // namespace core
