#include "Battle.h"
#include "BattleInternal.h"

#include "TestCheck.h"
#include <string>

int HandIndex(const core::Player& player, int card_id) {
  const auto& hand = player.hand();
  for (std::size_t index = 0; index < hand.size(); ++index) {
    if (hand[index] == card_id) {
      return static_cast<int>(index);
    }
  }
  return -1;
}

int main() {
  core::Battle battle;
  core::PlayerSetup setup;
  setup.hp = 20;
  setup.deck = {1, 2, 4, 5, 99};
  std::string error;

  battle.Setup({setup}, "test_attacker", 2026);
  CHECK(!battle.PlayCard(0, 0, &error) && !error.empty());
  CHECK(!battle.EndTurn(0, nullptr));
  battle.Start();
  core::Player* player = battle.GetPlayer(0);
  const core::Enemy* enemy = battle.GetEnemy();
  const auto opening = player->hand();
  CHECK(!battle.over() && !battle.win());
  CHECK(player->energy() == 3 && player->block() == 0);
  CHECK(!battle.PlayCard(1, 0, &error));
  CHECK(!battle.PlayCard(0, -1, &error));
  CHECK(!battle.PlayCard(0, 99, &error));
  CHECK(!battle.PlayCard(0, HandIndex(*player, 99), &error));
  CHECK(!battle.PlayCard(0, HandIndex(*player, 5), &error));
  CHECK(!battle.PlayCard(0, HandIndex(*player, 4), &error));
  CHECK(player->energy() == 3 && player->hand() == opening);
  CHECK(player->DiscardPileCount() == 0 && player->block() == 0 && enemy->hp() == 30);

  CHECK(battle.PlayCard(0, HandIndex(*player, 1), &error) && error.empty());
  CHECK(player->energy() == 2 && enemy->hp() == 24);
  CHECK(player->hand().size() == 4 && player->DiscardPileCount() == 1);
  CHECK(battle.PlayCard(0, HandIndex(*player, 2), &error));
  CHECK(player->energy() == 1 && player->block() == 5);
  CHECK(player->hand().size() == 3 && player->DiscardPileCount() == 2);

  CHECK(battle.EndTurn(0, &error) && error.empty());
  CHECK(player->hp() == 19 && player->block() == 0 && player->energy() == 3);
  CHECK(player->hand().size() == 5 && player->DiscardPileCount() == 0);
  CHECK(enemy->intent()->type == core::IntentType::kBlock);
  CHECK(battle.EndTurn(0, &error));
  CHECK(enemy->block() == 4 && enemy->intent()->type == core::IntentType::kAttack);
  CHECK(battle.PlayCard(0, HandIndex(*player, 1), &error));
  CHECK(enemy->block() == 0 && enemy->hp() == 22);

  setup.deck = {6};
  battle.Setup({setup}, "test_attacker", 2026);
  battle.Start();
  CHECK(battle.PlayCard(0, 0, &error));
  CHECK(battle.GetEnemy()->hp() == 28 && battle.GetPlayer(0)->block() == 3);

  setup.deck = {3, 3, 3, 3, 3};
  battle.Setup({setup}, "test_attacker", 2026);
  battle.Start();
  CHECK(battle.PlayCard(0, 0, &error));
  CHECK(battle.GetEnemy()->hp() == 20);
  CHECK(battle.PlayCard(0, 0, &error));
  CHECK(battle.PlayCard(0, 0, &error));
  CHECK(battle.over() && battle.win());
  CHECK(battle.GetEnemy()->hp() == 0);
  CHECK(!battle.EndTurn(0, &error) && !battle.PlayCard(0, 0, &error));
  CHECK(battle.GetPlayer(0)->hand().size() == 2);

  setup.hp = 4;
  battle.Setup({setup}, "test_attacker", 2026);
  battle.Start();
  CHECK(battle.EndTurn(0, &error));
  CHECK(battle.over() && !battle.win() && battle.GetPlayer(0)->hp() == 0);
  CHECK(battle.GetPlayer(0)->hand().empty());
  CHECK(!battle.PlayCard(0, 0, &error) && !battle.EndTurn(0, &error));

  core::PlayerSetup ally = setup;
  ally.hp = 20;
  battle.Setup({setup, ally}, "test_attacker", 2026);
  battle.Start();
  CHECK(battle.EndTurn(0, &error));
  CHECK(battle.GetPlayer(0)->ended() && battle.GetPlayer(0)->hp() == 4);
  CHECK(battle.GetPlayer(0)->hand().empty() && battle.GetPlayer(0)->DiscardPileCount() == 5);
  CHECK(!battle.PlayCard(0, 0, &error) && !battle.EndTurn(0, &error));
  CHECK(battle.EndTurn(1, &error));
  CHECK(!battle.over() && battle.GetPlayer(0)->hp() == 0);
  // [C集成-10] C（刘建韬）：双人局敌人攻击同时命中两名存活玩家，两人各受 6 点伤害。
  CHECK(battle.GetPlayer(1)->hp() == 14 && battle.GetPlayer(1)->hand().size() == 5);
  CHECK(battle.EndTurn(1, &error) && battle.EndTurn(1, &error));
  CHECK(battle.GetPlayer(1)->hp() == 8);

  battle.Setup({ally}, "test_booster", 2026);
  battle.Start();
  CHECK(battle.EndTurn(0, &error) && battle.GetPlayer(0)->hp() == 20);
  CHECK(battle.EndTurn(0, &error) && battle.GetPlayer(0)->hp() == 15);
  CHECK(battle.GetEnemy()->intent()->type == core::IntentType::kBuff);
}
