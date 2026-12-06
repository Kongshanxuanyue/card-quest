#include "BattleDeck.h"

#include <algorithm>
#include <random>

namespace core {

BattleDeck::BattleDeck(const std::vector<int>& cards, unsigned seed)
    : draw_pile_(cards) {
  std::mt19937 random(seed);
  std::shuffle(draw_pile_.begin(), draw_pile_.end(), random);
}

std::vector<int> BattleDeck::Draw(std::size_t count) {
  const std::size_t drawn_count = std::min(count, draw_pile_.size());
  std::vector<int> drawn;
  drawn.reserve(drawn_count);
  for (std::size_t i = 0; i < drawn_count; ++i) {
    drawn.push_back(draw_pile_.back());
    draw_pile_.pop_back();
  }
  return drawn;
}

std::size_t BattleDeck::DrawCount() const {
  return draw_pile_.size();
}

}  // namespace core
