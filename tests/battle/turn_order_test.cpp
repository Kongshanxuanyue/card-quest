#include "Battle.h"
#include "BattleInternal.h"
#include "TestCheck.h"

#include <iostream>
#include <string>

// 双人演示：一方打出施毒牌，另一方结束后才会触发本轮的毒伤和敌人行动。
int main() {
  core::PlayerSetup host;
  host.name = "甲";
  host.deck = {2};
  host.relics = {"bronze_clasp", "wrist_wrap", "brace"};
  core::PlayerSetup guest;
  guest.name = "乙";
  guest.deck = {10};
  guest.relics = {"dropper"};

  for (int first : {0, 1}) {
    core::Battle battle;
    core::Battle client;
    battle.Setup({host, guest}, "test_attacker", 1226);
    battle.Start();
    auto& hero = *battle.GetPlayer(0);
    auto& enemy = *battle.GetEnemy();
    const int initial_hp = enemy.hp();
    CHECK(hero.block() == 4);
    CHECK(battle.PlayCard(1, 0, nullptr));
    CHECK(enemy.poison() == 4);
    CHECK(battle.EndTurn(first, nullptr));
    CHECK(battle.turn() == 1 && enemy.hp() == initial_hp);
    CHECK(enemy.poison() == 4 && battle.GetPlayer(1)->hp() == guest.hp);
    CHECK(hero.block() == (first == 0 ? 6 : 4));
    CHECK(hero.strength() == (first == 0 ? 1 : 0));
    CHECK(client.ApplySnapshot(battle.Serialize()));
    CHECK(client.GetPlayer(first)->ended());
    CHECK(!client.GetPlayer(1 - first)->ended());
    CHECK(battle.EndTurn(1 - first, nullptr));
    CHECK(battle.turn() == 2 && enemy.hp() == initial_hp - 4);
    CHECK(enemy.poison() == 3);
    CHECK(hero.hp() == host.hp && hero.block() == 0 && hero.strength() == 1);
    // 队长集成版同时改了双人血量和攻击目标。两条规则应当成对出现。
    const int guest_hp = battle.GetPlayer(1)->hp();
    CHECK((initial_hp == 57 && guest_hp == guest.hp - 6) ||
          (initial_hp == 30 && guest_hp == guest.hp));
    CHECK(client.ApplySnapshot(battle.Serialize()));
    CHECK(client.Serialize() == battle.Serialize());
    std::cout << "first seat=" << first << ", enemy HP " << initial_hp
              << " -> " << enemy.hp() << ", poison 4 -> " << enemy.poison()
              << ", hero HP=" << hero.hp() << ", strength=" << hero.strength()
              << ", guest HP=" << guest_hp << '\n';
  }
}
