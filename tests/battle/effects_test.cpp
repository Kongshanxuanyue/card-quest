#include "Battle.h"
#include "BattleInternal.h"
#include "TestCheck.h"

int main() {
  core::PlayerSetup p;
  p.hp = 38;
  p.max_hp = 40;
  p.deck = {16};
  p.relics = {"bronze_clasp", "tuning_key", "brace", "wrist_wrap", "dew_cup", "mending_kit"};
  auto q = p;
  q.deck = {3};
  q.relics.clear();
  core::Battle b, client;
  b.Setup({p, q}, "mirror", 18);
  b.Start();
  auto hero = b.GetPlayer(0);
  auto enemy = b.GetEnemy();
  CHECK(hero->block() == 4 && hero->strength() == 1);
  CHECK(b.PlayCard(0, 0, nullptr));
  CHECK(hero->strength() == 3 && hero->energy() == 4);
  CHECK(enemy->vulnerable() == 2 && enemy->IntentText() == "护盾 +6");
  CHECK(client.ApplySnapshot(b.Serialize()) && client.Serialize() == b.Serialize());
  CHECK(b.EndTurn(0, nullptr));
  CHECK(hero->strength() == 4 && hero->hp() == 39 && hero->block() == 6);
  CHECK(!b.EndTurn(0, nullptr) && enemy->vulnerable() == 2);
  CHECK(b.PlayCard(1, 0, nullptr));
  CHECK(enemy->hp() == 138 && enemy->IntentText() == "攻击 6");
  CHECK(b.EndTurn(1, nullptr) && enemy->vulnerable() == 1 && hero->hp() == 39);
  CHECK(b.PlayCard(0, 0, nullptr));
  CHECK(b.EndTurn(0, nullptr) && b.EndTurn(1, nullptr));
  CHECK(hero->hp() == 40 && hero->strength() == 6);
  p.relics.clear();
  p.deck = {17};
  b.Setup({p}, "test_attacker", 12);
  b.Start();
  CHECK(b.PlayCard(0, 0, nullptr));
  CHECK(client.ApplySnapshot(b.Serialize()) == false);
  core::Battle solo;
  CHECK(solo.ApplySnapshot(b.Serialize()) && solo.GetPlayer(0)->retaining_block());
  CHECK(b.EndTurn(0, nullptr) && b.GetPlayer(0)->block() == 5);
  CHECK(b.EndTurn(0, nullptr) && b.GetPlayer(0)->block() == 0);
  p.relics = {"mending_kit"};
  q = p;
  q.hp = 0;
  for (int id : {15, 18}) {
    // [C集成-10] C（刘建韬）：双人局敌人生命为 1.9 倍，毒药需要叠两次才能一回合击杀。
    p.deck = {id, id};
    b.Setup({p, q}, "test_attacker", 7);
    b.Start();
    CHECK(b.PlayCard(0, 0, nullptr));
    if (id == 15) {
      CHECK(b.PlayCard(0, 0, nullptr));
      CHECK(b.EndTurn(0, nullptr));
    }
    CHECK(b.win() && b.GetPlayer(0)->hp() == 40 && b.GetPlayer(1)->hp() == 0);
    CHECK(!b.EndTurn(0, nullptr));
  }
}
