#include "Battle.h"
#include "BattleInternal.h"
#include "TestCheck.h"

#include <algorithm>
#include <string>

namespace {
int Index(core::Battle& battle, int id) {
  const auto& hand = battle.GetPlayer(0)->hand();
  const auto card = std::find(hand.begin(), hand.end(), id);
  CHECK(card != hand.end());
  return static_cast<int>(card - hand.begin());
}
}  // namespace

int main() {
  core::PlayerSetup hero;
  hero.name = "甲";
  hero.deck = {10, 13, 2};
  hero.relics = {"dropper", "wrist_wrap", "brace"};
  core::PlayerSetup guest;
  guest.name = "甲";
  core::Battle host;
  core::Battle client;
  host.Setup({hero, guest}, "test_attacker", 1226);
  host.Start();
  CHECK(host.PlayCard(0, Index(host, 10), nullptr));
  CHECK(host.log().back().find("施毒4") != std::string::npos);
  CHECK(host.PlayCard(0, Index(host, 13), nullptr));
  CHECK(host.log().back().find("耗毒4，敌失血4，施毒3") != std::string::npos);
  CHECK(host.PlayCard(0, Index(host, 2), nullptr));
  CHECK(host.log().back().find("护盾+5") != std::string::npos);
  CHECK(host.EndTurn(0, nullptr));
  CHECK(host.log().back() == "主方·甲结束回合，护盾+2，力量+1");
  CHECK(host.EndTurn(1, nullptr));
  const auto& log = host.log();
  CHECK(log.size() >= 4);
  CHECK(log[log.size() - 4] == "中毒使敌人失去 3 点生命，剩余 2 层");
  CHECK(log[log.size() - 3] == "测试敌人 · 全体攻击 6");
  CHECK(log[log.size() - 2] == "主方·甲 格挡 6，失血 0");
  CHECK(log.back() == "客方·甲 格挡 0，失血 6");
  CHECK(client.ApplySnapshot(host.Serialize()));
  CHECK(client.log() == host.log());

  // 应记录真实扣血，致命毒伤不再产生敌人行动日志。
  hero.deck = {15};
  host.Setup({hero}, "test_attacker", 1);
  host.Start();
  CHECK(host.PlayCard(0, 0, nullptr));
  CHECK(host.EndTurn(0, nullptr));
  CHECK(host.win());
  CHECK(host.log().back().find("中毒使敌人失去 30 点生命") == 0);

  // 长局只压缩发给客机的历史范围，保留最新完整行和本机的原记录。
  host.Setup({hero, guest}, "test_idle", 1);
  host.Start();
  for (int round = 0; round < 1000; ++round) {
    CHECK(host.EndTurn(0, nullptr));
    CHECK(host.EndTurn(1, nullptr));
  }
  const std::string state = host.Serialize();
  CHECK(state.size() < 20 * 1024);
  CHECK(client.ApplySnapshot(state));
  CHECK(client.turn() == 1001 && client.Serialize() == state);
  CHECK(!client.log().empty() && client.log().size() < host.log().size());
  CHECK(std::equal(client.log().rbegin(), client.log().rend(), host.log().rbegin()));
}
