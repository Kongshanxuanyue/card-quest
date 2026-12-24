#include "BattleDeck.h"

#include <algorithm>
#include "TestCheck.h"
#include <vector>

int main() {
  const std::vector<int> cards{10, 11, 11, 12, 20, 21, 21, 22, 23, 24};
  core::BattleDeck first(cards, 2026);
  core::BattleDeck replay(cards, 2026);
  CHECK(first.Draw(0).empty() && first.DrawCount() == cards.size());
  const auto first_hand = first.Draw(5);
  CHECK(first_hand.size() == 5 && first_hand == replay.Draw(5));
  CHECK(first.DrawCount() == 5);

  const auto rest = first.Draw(30);
  CHECK(rest.size() == 5 && rest == replay.Draw(30));
  CHECK(first.DrawCount() == 0 && first.Draw(1).empty());
  CHECK(core::BattleDeck({}, 2026).Draw(5).empty());

  auto all = first_hand;
  all.insert(all.end(), rest.begin(), rest.end());
  std::sort(all.begin(), all.end());
  CHECK(all == cards);

  core::BattleDeck chunked(cards, 2026);
  auto sequential = chunked.Draw(1);
  const auto next = chunked.Draw(4);
  sequential.insert(sequential.end(), next.begin(), next.end());
  CHECK(sequential == first_hand);
}
