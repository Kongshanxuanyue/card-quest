#include "Battle.h"
#include "BattleInternal.h"
#include <algorithm>
#include "TestCheck.h"

int main() {
  using namespace core;
  PlayerSetup a, b;
  a.deck = {1, 2, 1, 2, 1, 2, 1};
  b.deck = {2, 7, 7, 2, 2, 2, 7, 2, 7, 7, 2, 7};
  Battle host, guest;
  host.Setup({a, b}, "test_idle", 42);
  host.Start();
  std::sort(b.deck.begin(), b.deck.end());
  for (int i = 0; i < 5; ++i) {
    auto data = host.Serialize();
    CHECK(guest.ApplySnapshot(data));
    auto local = host.GetPlayer(1);
    auto remote = guest.GetPlayer(1);
    CHECK(remote->HasPileDetails());
    CHECK(remote->AllCards() == b.deck);
    CHECK(remote->DrawCards() == local->DrawCards());
    CHECK(remote->DiscardCards() == local->DiscardCards());
    CHECK(guest.log() == host.log() && host.Serialize() == data);
    const auto start = data.find("客方抽牌堆编号 ");
    CHECK(start != std::string::npos);
    const auto first_end = data.find('~', start);
    CHECK(first_end != std::string::npos);
    const auto end = data.find('~', first_end + 1);
    CHECK(end != std::string::npos);
    // 单独缺一条或重复发送摘要都应被拒绝，客户端保留原状态。
    auto missing_draw = data;
    missing_draw.erase(start, first_end + 1 - start);
    CHECK(!guest.ApplySnapshot(missing_draw) && guest.Serialize() == data);
    auto missing_discard = data;
    missing_discard.erase(first_end + 1, end - first_end);
    CHECK(!guest.ApplySnapshot(missing_discard) && guest.Serialize() == data);
    auto duplicate = data;
    duplicate.insert(start, data.substr(start, end + 1 - start));
    CHECK(!guest.ApplySnapshot(duplicate) && guest.Serialize() == data);
    // 去掉两条牌堆摘要，模拟旧版主机只发送张数的快照。
    auto legacy = data;
    legacy.erase(start, end + 1 - start);
    CHECK(guest.ApplySnapshot(legacy));
    CHECK(!guest.GetPlayer(1)->HasPileDetails());
    data.insert(start + std::string("客方抽牌堆编号 ").size(), "1,");
    CHECK(!guest.ApplySnapshot(data) && guest.Serialize() == legacy);
    CHECK(host.PlayCard(1, 0, nullptr));
    CHECK(guest.ApplySnapshot(host.Serialize()));
    CHECK(guest.GetPlayer(1)->AllCards() == b.deck);
    CHECK(host.EndTurn(1, nullptr));
    CHECK(guest.ApplySnapshot(host.Serialize()));
    CHECK(guest.GetPlayer(1)->hand().empty());
    CHECK(guest.GetPlayer(1)->AllCards() == b.deck);
    CHECK(host.EndTurn(0, nullptr));
  }
}
