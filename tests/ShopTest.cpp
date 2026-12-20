// 链接 Run、EnemyCatalog 和联调版 Content，使用实际职业牌池。
#include "world/Shop.h"

#include <cstdlib>
#include <iostream>
#include <set>

using namespace core;
namespace {
void Check(bool ok, int line) {
  if (!ok) {
    std::cerr << "ShopTest failed at line " << line << '\n';
    std::exit(1);
  }
}
#define CHECK(x) Check((x), __LINE__)

void CheckStock(CharacterId role) {
  RunPlayer p;
  p.id = role;
  const auto pool = RewardCardIds(role);
  CHECK(!pool.empty());
  for (unsigned seed = 1; seed <= 100; ++seed) {
    const auto stock = ShopStock::Open(p, seed, 6);
    const auto repeat = ShopStock::Open(p, seed, 6);
    CHECK(stock.items.size() == std::min<size_t>(3, pool.size()) + 1);
    CHECK(stock.items.size() == repeat.items.size());
    std::set<int> cards;
    for (size_t i = 0; i < stock.items.size(); ++i) {
      const auto& item = stock.items[i];
      CHECK(item.card == repeat.items[i].card && item.relic == repeat.items[i].relic);
      if (item.card) {
        CHECK(cards.insert(item.card).second);
        CHECK(std::find(pool.begin(), pool.end(), item.card) != pool.end());
        CHECK(item.price == 35 || item.price == 55);
      } else {
        CHECK(item.price == 80 && (item.relic == "herb_pouch" ||
              (role == CharacterId::kPoisoner && item.relic == "dropper")));
      }
    }
  }
  p.relics = {"herb_pouch", "dropper"};
  CHECK(ShopStock::Open(p, 1, 6).items.size() == std::min<size_t>(3, pool.size()));
}

void CheckPayments() {
  RunPlayer p;
  auto s = ShopStock::Open(p, 42, 6);
  CHECK(s.items.size() == 3);
  const int basic = s.items[0].card == 3 ? 0 : 1;
  CHECK(s.items[basic].price == 35 && s.items[1-basic].price == 55);
  p.coins = 34;
  CHECK(!s.Buy(p, basic) && !s.Buy(p, -1) && !s.Buy(p, 3));
  CHECK(p.coins == 34 && p.deck.empty() && !s.items[basic].sold);
  p.coins = 35;
  CHECK(s.Buy(p, basic) && p.coins == 0 && p.deck == std::vector<int>{3});
  p.coins = 135;
  CHECK(!s.Buy(p, basic) && p.coins == 135);
  CHECK(s.Buy(p, 1-basic) && p.coins == 80);
  CHECK(s.Buy(p, 2) && p.coins == 0 && p.relics.size() == 1);
  p.coins = 200;
  CHECK(!s.Buy(p, 2) && p.coins == 200);
  p.deck = {1, 2, 2, 2, 2, 2};
  CHECK(!s.Remove(p, 0) && !s.Remove(p, -1) && !s.Remove(p, 6));
  CHECK(p.coins == 200 && p.deck.size() == 6);
  CHECK(s.Remove(p, 1) && p.deck.size() == 5 && p.coins == 150);
  auto next = ShopStock::Open(p, 42, 12);
  CHECK(next.removal_price == 65 && !next.Remove(p, 1));
  p.deck.push_back(2);
  CHECK(!s.Remove(p, 1));
  p.coins = 64;
  CHECK(!next.Remove(p, 1) && p.coins == 64);
  p.coins = 65;
  CHECK(next.Remove(p, 1) && p.coins == 0);
  CHECK(ShopStock::Open(p, 42, 25).removal_price == 80);
  CHECK(ShopStock::CanRemove({9, 2, 2, 2, 2, 2}, 1));
}

void CheckRun() {
  auto& run = Run::Get();
  run.NewGame(CharacterId::kWarrior, 42);
  const auto deck = run.players().front().deck;
  auto trial = run.CreateTowerPreview(Run::Layout::kFixed);
  CHECK(trial && trial->AdvancePreview(0) && trial->AdvancePreview(0));
  trial->ChooseNode(0);
  const auto t = trial->room_ticket();
  CHECK(trial->shop(t) && trial->BuyShopItem(t, 2));
  CHECK(trial->RemoveShopCard(t, 0) && trial->players()[0].coins == 50);
  CHECK(trial->floor() == 2 && trial->LeaveShop(t) && trial->floor() == 3);
  CHECK(run.players()[0].coins == 30 && run.players()[0].deck == deck && run.floor() == 0);

  run.StartTowerRun(CharacterId::kWarrior, 42, Run::Layout::kFixed);
  for (int f = 0; f < 2; ++f) {
    run.ChooseNode(0);
    run.EnsureReward();
    run.TakeReward(-1, -1);
  }
  run.ChooseNode(0);
  const auto ticket = run.room_ticket();
  CHECK(run.shop(ticket) && run.players()[0].coins == 60);
  CHECK(!run.BuyShopItem(ticket, 2) && !run.BuyShopItem(0, 0));
  CHECK(run.RemoveShopCard(ticket, 0) && run.players()[0].coins == 10);
  CHECK(run.floor() == 2 && run.shop(ticket)->removal_used);
  CHECK(run.LeaveShop(ticket) && !run.LeaveShop(ticket) && run.floor() == 3);
  CHECK(!run.shop(ticket) && !run.BuyShopItem(ticket, 0));
  run.ChooseNode(0);
  run.EnsureReward();
  run.TakeReward(-1, -1);
  run.ChooseNode(0);
  CHECK(run.shop(run.room_ticket()) && run.shop(run.room_ticket())->removal_price == 65);
  CHECK(!run.LeaveShop(ticket) && run.LeaveShop(run.room_ticket()) && run.floor() == 5);
  run.StartTowerRun(CharacterId::kWarrior, 42, Run::Layout::kFixed);
  CHECK(run.players()[0].shop_removals == 0 && run.players()[0].coins == 30);
}
}  // namespace

int main() {
  CheckStock(CharacterId::kWarrior);
  CheckStock(CharacterId::kPoisoner);
  CheckPayments();
  CheckRun();
  std::cout << "ShopTest passed\n";
}
