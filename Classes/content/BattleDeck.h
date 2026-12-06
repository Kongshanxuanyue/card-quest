#pragma once

#include <cstddef>
#include <vector>

namespace core {

// A 模块内部的抽牌堆。每次开战时用本场种子创建。
class BattleDeck {
 public:
  BattleDeck(const std::vector<int>& cards, unsigned seed);

  // 牌堆不足时，抽取剩余的所有卡牌。
  std::vector<int> Draw(std::size_t count);
  std::size_t DrawCount() const;

 private:
  std::vector<int> draw_pile_;
};

}  // namespace core
