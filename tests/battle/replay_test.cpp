#include "Battle.h"
#include "BattleInternal.h"
#include "TestCheck.h"

#include <algorithm>
#include <vector>

// 只有第一场反复查看牌堆。两场之后的每一步都应得到相同结果。
int main() {
  core::PlayerSetup setup;
  setup.deck = {2, 2, 7, 7, 2, 7, 17, 17, 2, 7, 2, 17};
  core::Battle viewed;
  core::Battle baseline;
  viewed.Setup({setup}, "test_idle", 1226);
  baseline.Setup({setup}, "test_idle", 1226);
  viewed.Start();
  baseline.Start();
  std::sort(setup.deck.begin(), setup.deck.end());
  for (int turn = 1; turn <= 8; ++turn) {
    const auto& player = *viewed.GetPlayer(0);
    CHECK(viewed.turn() == turn);
    CHECK(player.hand().size() == 5);
    CHECK(viewed.Serialize() == baseline.Serialize());
    const auto draw = player.DrawCards();
    const auto discard = player.DiscardCards();
    CHECK(std::is_sorted(draw.begin(), draw.end()));
    CHECK(std::is_sorted(discard.begin(), discard.end()));
    CHECK(player.AllCards() == setup.deck);
    CHECK(viewed.PlayCard(0, 0, nullptr));
    CHECK(baseline.PlayCard(0, 0, nullptr));
    CHECK(viewed.Serialize() == baseline.Serialize());
    CHECK(player.AllCards() == setup.deck);
    CHECK(viewed.EndTurn(0, nullptr));
    CHECK(baseline.EndTurn(0, nullptr));
    CHECK(viewed.Serialize() == baseline.Serialize());
  }
}
