#include "BattleDeck.h"

#include <algorithm>

namespace core {

std::vector<int> BattleDeck::DrawCards() const {
  auto cards = draw_pile_;
  std::sort(cards.begin(), cards.end());
  return cards;
}

std::vector<int> BattleDeck::DiscardCards() const {
  auto cards = discard_pile_;
  std::sort(cards.begin(), cards.end());
  return cards;
}

BattleDeck::BattleDeck(const std::vector<int>& cards, unsigned seed)
    : draw_pile_(cards), random_(seed) {
  std::shuffle(draw_pile_.begin(), draw_pile_.end(), random_);
}

std::vector<int> BattleDeck::Draw(std::size_t count) {
  const std::size_t drawn_count =
      std::min(count, draw_pile_.size() + discard_pile_.size());
  std::vector<int> drawn;
  drawn.reserve(drawn_count);
  for (std::size_t i = 0; i < drawn_count; ++i) {
    if (draw_pile_.empty()) {
      draw_pile_.swap(discard_pile_);
      std::shuffle(draw_pile_.begin(), draw_pile_.end(), random_);
    }
    drawn.push_back(draw_pile_.back());
    draw_pile_.pop_back();
  }
  return drawn;
}

void BattleDeck::Discard(int card_id) {
  discard_pile_.push_back(card_id);
}

void BattleDeck::DiscardAll(const std::vector<int>& cards) {
  discard_pile_.insert(discard_pile_.end(), cards.begin(), cards.end());
}

std::size_t BattleDeck::DrawCount() const {
  return draw_pile_.size();
}

std::size_t BattleDeck::DiscardCount() const {
  return discard_pile_.size();
}

}  // namespace core
