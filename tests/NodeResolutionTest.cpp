// 链接 Run.cpp、EnemyCatalog.cpp 和联调版 Content.cpp。
#include "world/RunInternal.h"

#include <cstdlib>
#include <iostream>
#include <set>

using namespace core;
namespace {
void Check(bool ok, int line) {
  if (!ok) {
    std::cerr << "NodeResolutionTest failed at line " << line
              << ", floor " << Run::Get().floor() + 1 << '\n';
    std::exit(1);
  }
}
#define CHECK(x) Check((x), __LINE__)

void NoRewards(Run& run) {
  CHECK(run.RollReward().empty() && run.EnsureReward().empty());
  CHECK(run.RollLoot().empty() && run.last_loot().empty());
  run.TakeReward(-1, -1);
}

void CheckTower(bool win) {
  auto& run = Run::Get();
  run.StartTowerRun(CharacterId::kWarrior, 12345, Run::Layout::kFixed);
  const int path[] = {0, 1, 1, 1, 2, 1, 1, 1, 2, 2, 2, 1, 2, 2, 0};
  std::set<NodeType> types;
  Run::RoomTicket oldShop = 0;
  for (int f = 0; f < 15; ++f) {
    const int i = path[f];
    CHECK(run.floor() == f && run.CanEnterNode(i));
    run.SetVote(i);
    run.ChooseNode(i);
    const auto ticket = run.room_ticket();
    run.ChooseNode(i);
    CHECK(ticket && run.room_ticket() == ticket && run.chosen_node() == i);
    const auto type = run.current_node_type();
    types.insert(type);
    CHECK(!run.LeaveShop(oldShop));
    if (type != room::kShop) CHECK(!run.LeaveShop(ticket));
    if (type != room::kRest) CHECK(!run.ConfirmRest(ticket));
    if (type != room::kEvent) CHECK(!run.CompleteEvent(ticket));
    if (type == NodeType::kBattle || type == room::kElite) {
      run.SetHp(0, 25);
      CHECK(!run.EnsureReward().empty());
      run.TakeReward(99, -1);
      CHECK(run.floor() == f && run.chosen_node() == i);
      run.TakeReward(-1, -1);
      run.TakeReward(-1, -1);
    } else {
      const auto relics = run.players()[0].relics;
      NoRewards(run);
      CHECK(run.players()[0].relics == relics && run.vote_node() == i);
      if (type == room::kShop) {
        CHECK(run.LeaveShop(ticket) && !run.LeaveShop(ticket));
        oldShop = ticket;
      } else if (type == room::kEvent) {
        CHECK(run.CompleteEvent(ticket) && !run.CompleteEvent(ticket));
      } else if (type == room::kRest) {
        CHECK(run.ConfirmRest(ticket) && !run.ConfirmRest(ticket));
      } else {
        CHECK(f == 14 && type == NodeType::kBoss);
        run.SetHp(0, win ? 8 : 0);
        NoRewards(run);
        CHECK(run.chapter_finished() && !run.CanEnterNode(0));
      }
    }
    CHECK(run.chosen_node() == -1 && run.vote_node() == -1 && !run.room_ticket());
    CHECK(run.visited_node(f) == (f == 14 && !win ? -1 : i));
    CHECK(run.floor() == (f == 14 ? 14 : f + 1));
  }
  CHECK(types.size() == 6);
}

void CheckRestart() {
  auto& run = Run::Get();
  Run::RoomTicket old = 0;
  for (int n = 0; n < 2; ++n) {
    run.StartTowerRun(CharacterId::kWarrior, 7, Run::Layout::kFixed);
    CHECK(!run.chapter_finished() && run.floor() == 0 && run.visited_node(0) == -1);
    run.ChooseNode(0);
    run.EnsureReward();
    run.TakeReward(-1, -1);
    run.ChooseNode(1);
    CHECK(!run.CompleteEvent(old));
    old = run.room_ticket();
    CHECK(old && run.floor() == 1);
    run.Reset();
    CHECK(!run.CompleteEvent(old) && run.players().empty() && run.last_seed() == 7);
  }
  run.StartTowerRun(CharacterId::kWarrior, 7, Run::Layout::kFixed);
  run.ChooseNode(0);
  run.SetHp(0, 0);
  NoRewards(run);
  CHECK(run.floor() == 0 && run.visited_node(0) == -1 && run.chapter_finished());
}

void CheckCoop(bool win) {
  auto& run = Run::Get();
  run.NewCoopGame(CharacterId::kWarrior, 5);
  run.SetCharacter(1, CharacterId::kPoisoner);
  for (int f = 0; f < run.floor_count() - 1; ++f) {
    run.ChooseNode(0);
    run.SetHp(0, 0);
    run.SetHp(1, 20);
    CHECK(!run.chapter_finished() && run.EnsureReward().size() == 2);
    run.TakeReward(-1, -1);
  }
  run.ChooseNode(0);
  run.SetHp(0, 0);
  run.SetHp(0, 0);
  CHECK(!run.chapter_finished());
  run.SetHp(1, win ? 5 : 0);
  NoRewards(run);
  CHECK(run.chapter_finished() && run.floor() == 7 && run.visited_node(7) == (win ? 0 : -1));
}
}  // namespace

int main() {
  CheckTower(true);
  CheckTower(false);
  CheckRestart();
  CheckCoop(true);
  CheckCoop(false);
  std::cout << "NodeResolutionTest passed\n";
}
