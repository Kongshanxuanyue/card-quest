#include "Battle.h"
#include "BattleInternal.h"

#include "TestCheck.h"
#include <string>

int FindInHand(const core::Player& player, int card_id) {
  const auto& hand = player.hand();
  for (std::size_t index = 0; index < hand.size(); ++index) {
    if (hand[index] == card_id) {
      return static_cast<int>(index);
    }
  }
  return -1;
}

int main() {
  core::PlayerSetup setup;
  setup.deck = {1, 1, 1, 7, 7, 7};

  // 先确定同一种子下，起手发完后抽牌堆里剩的是哪张。
  core::BattleDeck reference(setup.deck, 2026);
  reference.Draw(5);
  const auto tail = reference.Draw(1);
  CHECK(tail.size() == 1);

  core::Battle battle;
  std::string error;
  battle.Setup({setup}, "test_attacker", 2026);
  battle.Start();
  core::Player* player = battle.GetPlayer(0);
  CHECK(battle.PlayCard(0, FindInHand(*player, 1), &error));
  CHECK(player->DrawPileCount() == 1 && player->DiscardPileCount() == 1);

  const int draw_index = FindInHand(*player, 7);
  CHECK(draw_index >= 0);
  auto expected = player->hand();
  expected.erase(expected.begin() + draw_index);
  expected.push_back(tail.front());
  expected.push_back(1);
  CHECK(battle.PlayCard(0, draw_index, &error) && error.empty());
  CHECK(player->hand() == expected);
  CHECK(player->energy() == 1);
  CHECK(player->DrawPileCount() == 0 && player->DiscardPileCount() == 1);
  CHECK(battle.GetEnemy()->hp() == 24);

  setup.deck = {7};
  battle.Setup({setup}, "test_attacker", 2026);
  battle.Start();
  player = battle.GetPlayer(0);
  CHECK(battle.PlayCard(0, 0, &error));
  CHECK(player->hand().empty() && player->DiscardPileCount() == 1);
  CHECK(battle.EndTurn(0, &error));
  CHECK(player->hand().size() == 1 && player->hand().front() == 7);

  setup.deck = {8};
  battle.Setup({setup}, "test_attacker", 2026);
  battle.Start();
  player = battle.GetPlayer(0);
  CHECK(!battle.PlayCard(0, 0, &error) && !error.empty());
  CHECK(player->energy() == 3 && player->hand().size() == 1);
  CHECK(player->DiscardPileCount() == 0);

  setup.deck = {9, 1, 9, 1, 1, 1};
  battle.Setup({setup}, "test_attacker", 2026);
  battle.Start();
  player = battle.GetPlayer(0);
  CHECK(battle.PlayCard(0, FindInHand(*player, 9), &error));
  CHECK(player->hand().size() == 5 && player->DiscardPileCount() == 1);
  CHECK(player->energy() == 2 && battle.GetEnemy()->hp() == 28);
}
