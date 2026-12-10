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
  const std::vector<std::string>& relics() const;
  const std::vector<int>& hand() const;
  std::size_t DrawPileCount() const;
  void DrawToHand(std::size_t count);

 private:
  CharacterId id_;
  std::string name_;
  int hp_;
  int max_hp_;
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
  // 敌人没有配置行动时返回 nullptr。
  const Intent* intent() const;

 private:
  std::string name_;
  int hp_;
  int max_hp_;
  std::vector<Intent> pattern_;
};

}  // namespace core
