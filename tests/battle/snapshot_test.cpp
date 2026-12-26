#include "Battle.h"
#include "BattleInternal.h"
#include "TestCheck.h"
#include <string>

int main() {
  core::PlayerSetup host, guest;
  host.name = "甲";
  host.deck = {10, 10, 10, 10, 10, 10};
  guest.name = "乙";
  // [C集成-10] C（刘建韬）：双人局敌人生命提升为 1.9 倍，客方改用高伤害牌一回合结束战斗。
  guest.deck = {18, 18, 18, 18, 18, 18};
  guest.relics = {"herb_pouch"};
  core::Battle battle, copy;
  std::string error;
  battle.Setup({host, guest}, "test_booster", 99);
  battle.Start();
  auto sync = [&] {
    const auto data = battle.Serialize();
    CHECK(copy.ApplySnapshot(data));
    CHECK(copy.Serialize() == data);
    CHECK(!copy.EndTurn(1, &error));
    CHECK(!copy.PlayCard(0, 0, &error));
    CHECK(!copy.ApplySnapshot(data.substr(0, data.size() - 1)));
    CHECK(!copy.ApplySnapshot("P|broken@E|bad@L|@R|0|0"));
    CHECK(copy.Serialize() == data);
  };
  sync();
  CHECK(battle.PlayCard(0, 0, &error));
  CHECK(battle.EndTurn(0, &error));
  sync();
  CHECK(copy.GetPlayer(0)->ended() && copy.GetEnemy()->poison() == 3);
  CHECK(battle.EndTurn(1, &error));
  sync();
  CHECK(copy.turn() == 2 && copy.GetEnemy()->IntentText() == "攻击 5");
  while (!battle.over()) {
    CHECK(battle.PlayCard(1, 0, &error));
  }
  sync();
  CHECK(copy.win());
  host.hp = 1;
  guest.hp = 0;
  battle.Setup({host, guest}, "test_attacker", 8);
  battle.Start();
  CHECK(battle.EndTurn(0, &error));
  sync();
  CHECK(!copy.win() && copy.over());
}
