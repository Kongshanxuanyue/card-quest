#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "BattleDeck.h"
#include "Types.h"

namespace core {

struct EnemyDef;

// A 模块内部的玩家状态，每场战斗通过 PlayerSetup 重新创建。
class Player {
 public:
  Player(const PlayerSetup& setup, unsigned seed);

  CharacterId id() const;
  const std::string& name() const;
  int hp() const;
  int max_hp() const;
  int block() const;
  int energy() const;
  int strength() const;
  bool retaining_block() const;
  bool ended() const;
  const std::vector<std::string>& relics() const;
  const std::vector<int>& hand() const;
  std::size_t DrawPileCount() const;
  std::size_t DiscardPileCount() const;
  bool HasPileDetails() const;
  std::vector<int> DrawCards() const;
  std::vector<int> DiscardCards() const;
  std::vector<int> AllCards() const;
  void DrawToHand(std::size_t count);
  void BeginTurn();
  void FinishTurn();
  void DiscardCard(std::size_t hand_index);
  void SpendEnergy(int cost);
  void GainBlock(int amount);
  void TakeDamage(int amount);

 private:
  friend class Battle;
  int RelicValue(RelicTrigger trigger, RelicEffect effect) const;
  void Heal(int amount);
  // 兼容只提供张数的旧快照。
  int remote_draw_ = -1;
  int remote_discard_ = -1;
  CharacterId id_;
  std::string name_;
  int hp_;
  int max_hp_;
  int block_ = 0;
  int energy_ = 0;
  int strength_ = 0;
  bool retaining_block_ = false;
  bool ended_ = false;
  std::vector<std::string> relics_;
  BattleDeck deck_;
  std::vector<int> hand_;
};

class Enemy {
 public:
  explicit Enemy(const EnemyDef& definition);

  const std::string& name() const;
  int hp() const;
  int max_hp() const;
  int block() const;
  int poison() const;
  int vulnerable() const;
  void ReactToCard(CardType type);
  // 敌人没有配置行动时返回 nullptr。
  const Intent* intent() const;
  std::string IntentText() const;
  std::string IntentDisplay(int player_count) const;
  void TakeDamage(int amount);
  void AddPoison(int amount);
  int ConsumePoison();
  void TickPoison();
  void TakeTurn(std::vector<Player>& players);

 private:
  friend class Battle;
  int IntentAmount() const;
  std::string name_;
  int hp_;
  int max_hp_;
  int block_ = 0;
  int strength_ = 0;
  int poison_ = 0;
  int vulnerable_ = 0;
  bool mirror_ = false;
  std::vector<Intent> pattern_;
  std::size_t intent_index_ = 0;
};

}  // namespace core
