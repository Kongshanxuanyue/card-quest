#include "Battle.h"
#include "BattleInternal.h"

#include <algorithm>
#include "TestCheck.h"
#include <vector>

int main() {
  core::PlayerSetup setup;
  setup.deck = {1, 1, 2, 4, 5, 6};
  core::Battle battle;
  battle.Setup({setup, setup}, "example", 2026);

  core::Player* host = battle.GetPlayer(0);
  const core::Player* guest = battle.GetPlayer(1);
  CHECK(host->hand().empty() && host->DrawPileCount() == 6);

  host->DrawToHand(0);
  CHECK(host->hand().empty() && host->DrawPileCount() == 6);

  host->DrawToHand(5);
  CHECK(host->hand().size() == 5 && host->DrawPileCount() == 1);
  CHECK(guest->hand().empty() && guest->DrawPileCount() == 6);

  const std::vector<int> opening_hand = host->hand();
  host->DrawToHand(99);
  CHECK(host->hand().size() == 6 && host->DrawPileCount() == 0);
  CHECK(std::equal(opening_hand.begin(), opening_hand.end(), host->hand().begin()));

  auto all_cards = host->hand();
  std::sort(all_cards.begin(), all_cards.end());
  CHECK(all_cards == setup.deck);

  host->DrawToHand(1);
  CHECK(host->hand().size() == 6 && host->DrawPileCount() == 0);

  battle.Setup({setup}, "example", 2026);
  host = battle.GetPlayer(0);
  CHECK(host->hand().empty() && host->DrawPileCount() == 6);
  host->DrawToHand(2);
  host->DrawToHand(3);
  CHECK(host->hand() == opening_hand && host->DrawPileCount() == 1);
}
