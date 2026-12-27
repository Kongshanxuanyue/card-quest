#include "Battle.h"
#include "BattleInternal.h"
#include "TestCheck.h"

int main() {
  core::PlayerSetup player;
  player.name = "甲";
  player.deck = {1, 1, 1, 1, 1};
  core::Battle host, guest;
  host.Setup({player}, "test_attacker", 1226);
  host.Start();
  CHECK(host.GetEnemy() != nullptr);
  CHECK(host.GetEnemy()->IntentDisplay(host.player_count()) == "攻击 6");

  core::PlayerSetup other = player;
  other.name = "乙";
  host.Setup({player, other}, "test_attacker", 1226);
  host.Start();
  CHECK(host.GetEnemy() != nullptr);
  CHECK(host.GetEnemy()->IntentDisplay(host.player_count()) == "全体攻击 6");
  const std::string snapshot = host.Serialize();
  CHECK(snapshot.find("|攻击 6@L|") != std::string::npos);
  CHECK(guest.ApplySnapshot(snapshot));
  CHECK(guest.GetEnemy()->IntentDisplay(guest.player_count()) == "全体攻击 6");
  CHECK(guest.Serialize() == snapshot);

  std::string error;
  CHECK(host.EndTurn(0, &error));
  CHECK(host.EndTurn(1, &error));
  CHECK(host.GetPlayer(0)->hp() == player.hp - 6);
  CHECK(host.GetPlayer(1)->hp() == other.hp - 6);
  CHECK(host.GetEnemy()->IntentDisplay(host.player_count()) == "护盾 +4");

  host.Setup({player, other}, "test_booster", 1226);
  host.Start();
  CHECK(host.GetEnemy()->IntentDisplay(host.player_count()) == "力量 +2");
  CHECK(host.EndTurn(0, &error));
  CHECK(host.EndTurn(1, &error));
  CHECK(host.GetEnemy()->IntentDisplay(host.player_count()) == "全体攻击 5");
  CHECK(guest.ApplySnapshot(host.Serialize()));
  CHECK(guest.GetEnemy()->IntentDisplay(guest.player_count()) == "全体攻击 5");

  host.Setup({player, other}, "test_idle", 1226);
  host.Start();
  CHECK(host.GetEnemy()->IntentDisplay(host.player_count()) == "待机");
}
