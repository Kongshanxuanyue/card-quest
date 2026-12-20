// 使用本地联调版 Content 数据，链接 Run.cpp 和 EnemyCatalog.cpp。
#include "world/RunInternal.h"
#include "content/Content.h"

#include <algorithm>

#include <cstdlib>
#include <iostream>
#include <set>

using namespace core;
namespace {
void Check(bool ok, int line) {
  if (!ok) {
    std::cerr << "WalletTest failed at line " << line << ", floor "
              << Run::Get().floor() + 1 << '\n';
    std::exit(1);
  }
}
#define CHECK(x) Check((x), __LINE__)

void CheckTower(CharacterId role) {
  auto& run = Run::Get();
  run.StartTowerRun(role, 12345, Run::Layout::kFixed);
  int balance = 30;
  int elites = 0;
  std::set<std::string> owned;
  CHECK(run.players()[0].coins == balance);
  for (int index : {0, 0, 1, 2, 2, 1, 1, 1, 2, 2, 2, 1}) {
    const auto f = run.floor();
    const auto type = run.map()[f][index].type;
    const auto preview = PreviewPayout(run.players()[0], type);
    CHECK(run.players()[0].coins == balance && run.CanEnterNode(index));
    run.ChooseNode(index);
    if (type == room::kEvent) {
      CHECK(!preview.coins && run.RollLoot().empty());
      CHECK(run.CompleteEvent(run.room_ticket()));
      continue;
    }
    const auto initialDeck = run.players()[0].deck.size();
    const bool elite = type == room::kElite;
    if (elite) ++elites;
    const bool replacement = elite && elites > (role == CharacterId::kWarrior ? 1 : 2);
    const int expected = !elite ? 15 : replacement ? 70 : 30;
    CHECK(preview.coins == expected);
    CHECK(preview.relic_ids.empty() == (!elite || replacement));
    if (f % 2) run.RollLoot();
    const auto offers = run.EnsureReward();
    const auto pool = RewardCardIds(role);
    CHECK(!pool.empty() && offers.size() == 1);
    CHECK(offers[0].size() == std::min<size_t>(3, pool.size()));
    for (int card : offers[0]) {
      CHECK(std::find(pool.begin(), pool.end(), card) != pool.end());
    }
    const auto drop = run.last_loot().at(0).relic;
    if (elite && !replacement) {
      CHECK(drop == "herb_pouch" || (role == CharacterId::kPoisoner && drop == "dropper"));
      CHECK(owned.insert(drop).second);
    } else {
      CHECK(drop.empty());
    }
    balance += expected;
    CHECK(run.players()[0].coins == balance);
    CHECK(run.RollReward() == offers && run.EnsureReward() == offers);
    CHECK(run.RollLoot().at(0).relic == drop);
    run.TakeReward(99, -1);
    CHECK(run.floor() == f && run.players()[0].coins == balance);
    run.TakeReward(f % 2 ? 0 : -1, -1);
    run.TakeReward(0, -1);
    CHECK(run.floor() == f + 1 && run.players()[0].coins == balance);
    CHECK(run.players()[0].deck.size() == initialDeck + f % 2);
    if (f % 2) CHECK(run.players()[0].deck.back() == offers[0][0]);
    CHECK(run.players()[0].relics.size() == owned.size());
    if (f == 2) CHECK(balance == 75);
  }
  CHECK(elites == 3);
  std::cout << "tower coins=" << balance << " relics=" << owned.size() << '\n';
  run.StartTowerRun(role, 12345, Run::Layout::kFixed);
  CHECK(run.players()[0].coins == 30 && run.players()[0].relics.empty());
  run.ChooseNode(0);
  run.SetHp(0, 0);
  CHECK(run.EnsureReward().empty() && run.RollLoot().empty() && run.players()[0].coins == 30);
}

void CheckCoop() {
  auto& run = Run::Get();
  run.NewCoopGame(CharacterId::kWarrior, 123);
  run.SetCharacter(1, CharacterId::kPoisoner);
  const auto initial = run.SerializeMap();
  run.ChooseNode(0);
  CHECK(run.EnsureReward().size() == 2);
  const auto reward = run.SerializeReward();
  run.TakeReward(-1, 0);
  const auto next = run.SerializeMap();
  for (const auto& p : run.players()) CHECK(p.coins == 45 && p.relics.empty());
  run.Reset();
  CHECK(run.ApplyMap(initial));
  CHECK(run.ApplyReward(reward) && run.ApplyReward(reward));
  for (const auto& p : run.players()) CHECK(p.coins == 45);
  run.Reset();
  CHECK(run.ApplyMap(next) && run.ApplyMap(next));
  for (const auto& p : run.players()) CHECK(p.coins == 45);
  run.NewCoopGame(CharacterId::kWarrior, 123);
  run.SetCharacter(1, CharacterId::kPoisoner);
  CHECK(run.players()[0].coins == 30);
  for (int f = 0; f < run.floor_count() - 1; ++f) {
    run.ChooseNode(0);
    run.EnsureReward();
    run.TakeReward(-1, -1);
  }
  run.ChooseNode(0);
  run.SetHp(0, 1);
  CHECK(run.RollLoot().empty() && run.players()[0].coins == 135);
}
}  // namespace

int main() {
  CheckTower(CharacterId::kWarrior);
  CheckTower(CharacterId::kPoisoner);
  CheckCoop();
  std::cout << "WalletTest passed\n";
}
