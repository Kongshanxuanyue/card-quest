#include "Battle.h"
#include "BattleInternal.h"

#include "TestCheck.h"
#include <vector>

int main() {
  core::PlayerSetup holder;
  holder.deck = {1, 2, 3, 4, 5, 6, 7, 8, 9};
  core::PlayerSetup teammate = holder;
  teammate.relics = {"bronze_clasp", "wrong_trigger", "negative_draw", "unknown"};

  core::Battle battle;
  battle.Setup({holder, teammate}, "example", 2026);
  battle.Start();
  CHECK(battle.GetPlayer(0)->hand().size() == 5);
  CHECK(battle.GetPlayer(1)->hand().size() == 5);

  holder.relics = {"herb_pouch"};
  battle.Setup({holder, teammate}, "example", 2026);
  battle.Start();
  const std::vector<int> opening = battle.GetPlayer(0)->hand();
  CHECK(opening.size() == 6 && battle.GetPlayer(0)->DrawPileCount() == 3);
  CHECK(battle.GetPlayer(1)->hand().size() == 5);
  battle.Start();
  CHECK(battle.GetPlayer(0)->hand() == opening);
  CHECK(battle.GetPlayer(0)->DrawPileCount() == 3);

  battle.Setup({holder}, "example", 2026);
  battle.Start();
  CHECK(battle.GetPlayer(0)->hand() == opening);

  holder.relics = {"bonus_two"};
  battle.Setup({holder}, "example", 2026);
  battle.Start();
  CHECK(battle.GetPlayer(0)->hand().size() == 7);
  CHECK(battle.GetPlayer(0)->DrawPileCount() == 2);

  holder.relics = {"herb_pouch", "bonus_two"};
  battle.Setup({holder}, "example", 2026);
  battle.Start();
  CHECK(battle.GetPlayer(0)->hand().size() == 8);

  holder.deck = {42, 43};
  battle.Setup({holder}, "example", 2026);
  battle.Start();
  CHECK(battle.GetPlayer(0)->hand().size() == 2);
  CHECK(battle.GetPlayer(0)->DrawPileCount() == 0);
}
