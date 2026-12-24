#include "Battle.h"
#include "BattleInternal.h"

#include "TestCheck.h"
#include <vector>

int main() {
  core::PlayerSetup first;
  first.deck = {1, 1, 2, 4, 5, 6};
  core::PlayerSetup second;
  second.deck = {11, 12, 13};

  core::Battle battle;
  battle.Start();
  CHECK(battle.player_count() == 0);

  battle.Setup({first}, "example", 2026);
  CHECK(battle.GetPlayer(0)->hand().empty());
  CHECK(battle.GetPlayer(0)->DrawPileCount() == 6);
  battle.Start();
  const std::vector<int> original_hand = battle.GetPlayer(0)->hand();
  CHECK(original_hand.size() == 5);
  CHECK(battle.GetPlayer(0)->DrawPileCount() == 1);
  battle.Start();
  CHECK(battle.GetPlayer(0)->hand() == original_hand);
  CHECK(battle.GetPlayer(0)->DrawPileCount() == 1);

  battle.Setup({first, second}, "example", 2026);
  CHECK(battle.GetPlayer(0)->hand().empty());
  CHECK(battle.GetPlayer(1)->hand().empty());
  battle.Start();
  CHECK(battle.GetPlayer(0)->hand() == original_hand);
  CHECK(battle.GetPlayer(0)->DrawPileCount() == 1);
  CHECK(battle.GetPlayer(1)->hand().size() == 3);
  CHECK(battle.GetPlayer(1)->DrawPileCount() == 0);
  battle.Start();
  CHECK(battle.GetPlayer(1)->hand().size() == 3);

  core::PlayerSetup empty;
  battle.Setup({empty, first}, "example", 2026);
  battle.Start();
  CHECK(battle.GetPlayer(0)->hand().empty());
  CHECK(battle.GetPlayer(1)->hand().size() == 5);

  battle.Setup({first}, "example", 2026);
  battle.GetPlayer(0)->DrawToHand(2);
  battle.Start();
  CHECK(battle.GetPlayer(0)->hand() == original_hand);
  CHECK(battle.GetPlayer(0)->DrawPileCount() == 1);
}
