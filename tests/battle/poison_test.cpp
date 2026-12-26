#include "Battle.h"
#include "BattleInternal.h"

#include "TestCheck.h"
#include <string>

int PoisonCardIndex(const core::Player& player, int card_id) {
  const auto& hand = player.hand();
  for (std::size_t i = 0; i < hand.size(); ++i) {
    if (hand[i] == card_id) {
      return static_cast<int>(i);
    }
  }
  return -1;
}

int main() {
  core::Battle battle;
  core::PlayerSetup setup;
  std::string error;
  setup.deck = {10, 10, 12};
  battle.Setup({setup}, "test_attacker", 2026);
  battle.Start();
  auto* player = battle.GetPlayer(0);
  auto* enemy = battle.GetEnemy();
  CHECK(battle.PlayCard(0, PoisonCardIndex(*player, 10), &error));
  CHECK(battle.PlayCard(0, PoisonCardIndex(*player, 10), &error));
  CHECK(enemy->poison() == 6 && enemy->hp() == 30);
  CHECK(battle.EndTurn(0, &error));
  CHECK(enemy->poison() == 5 && enemy->hp() == 24);
  CHECK(battle.EndTurn(0, &error));
  CHECK(enemy->poison() == 4 && enemy->hp() == 19 && enemy->block() == 4);
  CHECK(battle.EndTurn(0, &error));
  CHECK(enemy->poison() == 3 && enemy->hp() == 15);

  setup.deck = {10, 12};
  battle.Setup({setup}, "test_attacker", 2026);
  battle.Start();
  player = battle.GetPlayer(0);
  enemy = battle.GetEnemy();
  CHECK(battle.EndTurn(0, &error) && battle.EndTurn(0, &error));
  CHECK(enemy->block() == 4 && enemy->hp() == 30);
  CHECK(battle.PlayCard(0, PoisonCardIndex(*player, 10), &error));
  CHECK(battle.PlayCard(0, PoisonCardIndex(*player, 12), &error));
  CHECK(enemy->block() == 0 && enemy->hp() == 26 && enemy->poison() == 0);
  CHECK(battle.EndTurn(0, &error) && enemy->hp() == 26);

  setup.deck = {12};
  battle.Setup({setup}, "test_attacker", 2026);
  battle.Start();
  CHECK(battle.PlayCard(0, 0, &error));
  CHECK(battle.GetEnemy()->hp() == 25 && battle.GetEnemy()->poison() == 0);

  setup.deck = {10, 11, 13};
  setup.relics = {"dropper"};
  battle.Setup({setup}, "test_attacker", 2026);
  battle.Start();
  player = battle.GetPlayer(0);
  enemy = battle.GetEnemy();
  CHECK(battle.PlayCard(0, PoisonCardIndex(*player, 10), &error));
  CHECK(enemy->poison() == 4);
  CHECK(battle.PlayCard(0, PoisonCardIndex(*player, 11), &error));
  CHECK(enemy->poison() == 7 && enemy->hp() == 26);
  CHECK(battle.PlayCard(0, PoisonCardIndex(*player, 13), &error));
  CHECK(enemy->poison() == 3 && enemy->hp() == 19);

  setup.relics.clear();
  setup.deck = {14};
  battle.Setup({setup}, "test_attacker", 2026);
  battle.Start();
  CHECK(!battle.PlayCard(0, 0, &error) && !error.empty());
  CHECK(battle.GetPlayer(0)->energy() == 3);
  CHECK(battle.GetPlayer(0)->hand().size() == 1);
  CHECK(battle.GetEnemy()->poison() == 0);

  setup.deck = {15};
  battle.Setup({setup}, "test_attacker", 2026);
  battle.Start();
  CHECK(battle.PlayCard(0, 0, &error));
  CHECK(battle.EndTurn(0, &error));
  CHECK(battle.over() && battle.win());
  CHECK(battle.GetPlayer(0)->hp() == setup.hp);
  CHECK(battle.GetEnemy()->intent()->type == core::IntentType::kAttack);

  setup.deck = {10};
  battle.Setup({setup, setup}, "test_attacker", 2026);
  battle.Start();
  CHECK(battle.PlayCard(0, 0, &error));
  CHECK(battle.EndTurn(0, &error));
  // [C集成-10] C（刘建韬）：双人局敌人生命为 1.9 倍，30 → 57，中毒结算后 54。
  CHECK(battle.GetEnemy()->poison() == 3 && battle.GetEnemy()->hp() == 57);
  CHECK(battle.EndTurn(1, &error));
  CHECK(battle.GetEnemy()->poison() == 2 && battle.GetEnemy()->hp() == 54);
}
