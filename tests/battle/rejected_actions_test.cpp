#include "Battle.h"
#include "BattleInternal.h"
#include "TestCheck.h"

#include <algorithm>
#include <string>

// 同时检查可见状态、日志和牌堆内容。最后用未插入非法操作的对照局验证后续抽牌。
int main() {
  core::PlayerSetup setup;
  // 只有四张其他牌，起手五张中必定有需要 4 能量的测试牌 5。
  setup.deck = {5, 5, 5, 5, 5, 1, 2, 7, 3};
  core::PlayerSetup ally;
  ally.deck = {1, 2, 7, 1, 2, 7, 2};
  core::Battle actual;
  core::Battle baseline;
  actual.Setup({setup, ally}, "mirror", 1226);
  baseline.Setup({setup, ally}, "mirror", 1226);
  actual.Start();
  baseline.Start();
  std::string error;
  const auto& player = *actual.GetPlayer(0);
  const auto draw = player.DrawCards();
  const auto discard = player.DiscardCards();
  const auto& hand = player.hand();
  const auto expensive = std::find(hand.begin(), hand.end(), 5);
  CHECK(expensive != hand.end());
  const int expensive_index = static_cast<int>(expensive - hand.begin());
  for (int index : {-1, expensive_index, 5}) {
    error.clear();
    CHECK(!actual.PlayCard(0, index, &error));
    CHECK(!error.empty());
    CHECK(actual.Serialize() == baseline.Serialize());
    CHECK(player.DrawCards() == draw);
    CHECK(player.DiscardCards() == discard);
  }
  CHECK(actual.EndTurn(0, &error) && error.empty());
  CHECK(baseline.EndTurn(0, nullptr));
  CHECK(!actual.EndTurn(0, &error) && !error.empty());
  error.clear();
  CHECK(!actual.PlayCard(0, 0, &error) && !error.empty());
  error.clear();
  CHECK(!actual.EndTurn(2, &error) && !error.empty());
  CHECK(actual.Serialize() == baseline.Serialize());
  CHECK(actual.EndTurn(1, &error) && error.empty());
  CHECK(baseline.EndTurn(1, nullptr));
  CHECK(actual.Serialize() == baseline.Serialize());
}
