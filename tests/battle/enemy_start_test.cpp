#include "Battle.h"
#include "BattleInternal.h"

#include "TestCheck.h"

int main() {
  core::PlayerSetup player;
  player.deck = {1, 2, 3, 4, 5, 6};

  core::Battle battle;
  battle.Start();
  CHECK(battle.GetEnemy() == nullptr);

  battle.Setup({player}, "test_attacker", 2026);
  CHECK(battle.GetEnemy() == nullptr);
  battle.Start();
  const core::Enemy* enemy = battle.GetEnemy();
  CHECK(enemy != nullptr);
  CHECK(enemy->name() == "测试敌人");
  CHECK(enemy->hp() == 30 && enemy->max_hp() == 30);
  CHECK(enemy->intent() != nullptr);
  CHECK(enemy->intent()->type == core::IntentType::kAttack);
  CHECK(enemy->intent()->value == 6);
  CHECK(battle.GetPlayer(0)->hp() == player.hp);
  CHECK(battle.GetPlayer(0)->hand().size() == 5);

  battle.Start();
  CHECK(battle.GetEnemy() == enemy);
  CHECK(enemy->intent()->value == 6);
  CHECK(battle.GetPlayer(0)->hand().size() == 5);

  battle.Setup({player, player}, "test_idle", 2026);
  CHECK(battle.GetEnemy() == nullptr);
  battle.Start();
  enemy = battle.GetEnemy();
  // [C集成-10] C（刘建韬）：双人局敌人生命按 1 + 0.9 × (人数 - 1) 放大，20 → 38。
  CHECK(enemy != nullptr && enemy->hp() == 38 && enemy->max_hp() == 38);
  CHECK(enemy->intent() == nullptr);
  CHECK(battle.GetPlayer(0)->hand().size() == 5);
  CHECK(battle.GetPlayer(1)->hand().size() == 5);

  battle.Setup({player}, "unknown", 2026);
  battle.Start();
  CHECK(battle.GetEnemy() == nullptr);
  CHECK(battle.GetPlayer(0)->hand().size() == 5);

  battle.Setup({player}, "", 2026);
  battle.Start();
  CHECK(battle.GetEnemy() == nullptr);
}
