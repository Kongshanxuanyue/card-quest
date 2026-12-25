#include "Battle.h"
#include "BattleInternal.h"

#include "TestCheck.h"
#include <string>
#include <vector>

int main() {
  core::Battle battle;
  CHECK(battle.player_count() == 0);
  CHECK(battle.GetPlayer(0) == nullptr);

  core::PlayerSetup host;
  host.name = "Warrior";
  host.hp = 31;
  host.max_hp = 50;
  host.deck = {1, 2, 1, 3, 4, 1};
  host.relics = {"starting_relic"};

  std::vector<core::PlayerSetup> input{host};
  battle.Setup(input, "enemy_one", 2026);
  CHECK(battle.player_count() == 1);
  CHECK(battle.GetPlayer(-1) == nullptr);
  CHECK(battle.GetPlayer(1) == nullptr);
  const core::Player* player = battle.GetPlayer(0);
  CHECK(player != nullptr);
  CHECK(player->id() == core::CharacterId::kWarrior);
  CHECK(player->name() == host.name);
  CHECK(player->hp() == 31 && player->max_hp() == 50);
  CHECK(player->relics() == host.relics);
  CHECK(player->DrawPileCount() == 6);
  CHECK(input[0].deck == host.deck);

  input[0].hp = 3;
  input[0].deck.clear();
  input[0].relics.clear();
  CHECK(player->hp() == 31 && player->DrawPileCount() == 6);
  CHECK(player->relics() == host.relics);

  battle.Setup({}, "invalid", 0);
  CHECK(battle.player_count() == 1 && battle.GetPlayer(0) == player);
  battle.Setup({host, host, host}, "invalid", 0);
  CHECK(battle.player_count() == 1 && battle.GetPlayer(0) == player);

  core::PlayerSetup client;
  client.id = core::CharacterId::kPoisoner;
  client.name = "Poisoner";
  client.hp = 22;
  client.max_hp = 38;
  client.deck = {7, 7, 8};

  battle.Setup({host, client}, "enemy_two", 2027);
  CHECK(battle.player_count() == 2);
  CHECK(battle.GetPlayer(0)->name() == "Warrior");
  CHECK(battle.GetPlayer(1)->name() == "Poisoner");
  CHECK(battle.GetPlayer(1)->id() == core::CharacterId::kPoisoner);
  CHECK(battle.GetPlayer(1)->hp() == 22 && battle.GetPlayer(1)->max_hp() == 38);
  CHECK(battle.GetPlayer(1)->DrawPileCount() == 3);
  CHECK(battle.GetPlayer(1)->relics().empty());
  CHECK(battle.GetPlayer(2) == nullptr);

  client.deck.clear();
  battle.Setup({client}, "enemy_three", 2028);
  CHECK(battle.player_count() == 1 && battle.GetPlayer(1) == nullptr);
  CHECK(battle.GetPlayer(0)->DrawPileCount() == 0);
  CHECK(battle.GetPlayer(0)->name() == client.name);
}
