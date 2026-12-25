#pragma once

#include <cstddef>
#include <random>
#include <vector>

namespace core {

// A 模块内部的抽牌堆和弃牌堆。每场战斗有自己的随机数序列。
class BattleDeck {
 public:
  BattleDeck(const std::vector<int>& cards, unsigned seed);

  // 抽牌堆抽空后洗回弃牌堆，两堆都空时停止。
  std::vector<int> Draw(std::size_t count);
  void Discard(int card_id);
  void DiscardAll(const std::vector<int>& cards);
  std::size_t DrawCount() const;
  std::size_t DiscardCount() const;
  // 只返回按编号排列的副本，避免展示下一张抽牌。
  std::vector<int> DrawCards() const;
  std::vector<int> DiscardCards() const;

 private:
  friend class Battle;
  std::vector<int> draw_pile_;
  std::vector<int> discard_pile_;
  std::mt19937 random_;
};

}  // namespace core
