#include "BattleDeck.h"

#include <algorithm>
#include "TestCheck.h"
#include <vector>

int main() {
  const std::vector<int> cards{1, 1, 2, 4, 5, 6};
  core::BattleDeck deck(cards, 2026);
  core::BattleDeck replay(cards, 2026);
  core::BattleDeck original(cards, 2026);
  const auto original_order = original.Draw(6);

  const auto used = deck.Draw(4);
  CHECK(used == replay.Draw(4));
  for (int card_id : used) {
    deck.Discard(card_id);
    replay.Discard(card_id);
  }
  CHECK(deck.DrawCount() == 2 && deck.DiscardCount() == 4);

  const auto next_hand = deck.Draw(5);
  CHECK(next_hand.size() == 5);
  CHECK(std::equal(original_order.begin() + 4, original_order.end(), next_hand.begin()));
  CHECK(next_hand == replay.Draw(5));
  CHECK(deck.DrawCount() == 1 && deck.DiscardCount() == 0);

  const auto last = deck.Draw(9);
  CHECK(last.size() == 1 && last == replay.Draw(9));
  std::vector<int> recycled(next_hand.begin() + 2, next_hand.end());
  recycled.push_back(last.front());
  auto expected = used;
  std::sort(recycled.begin(), recycled.end());
  std::sort(expected.begin(), expected.end());
  CHECK(recycled == expected);
  CHECK(deck.Draw(5).empty());

  core::BattleDeck exact({7, 8}, 2026);
  exact.Discard(9);
  CHECK(exact.Draw(2).size() == 2);
  CHECK(exact.DrawCount() == 0 && exact.DiscardCount() == 1);
  CHECK(exact.Draw(0).empty() && exact.DiscardCount() == 1);
  CHECK(exact.Draw(5) == std::vector<int>{9});
}
