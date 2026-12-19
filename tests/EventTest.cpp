// 联调测试，链接 Run、EnemyCatalog 和 Content。
#include "world/EventOffer.h"

#include <cstdlib>
#include <iostream>
#include <set>

using namespace core;
namespace {
using A = EventAction;
using K = EventKind;
void Check(bool ok, int line) {
  if (!ok) {
    std::cerr << "EventTest failed at line " << line << '\n';
    std::exit(1);
  }
}
#define CHECK(x) Check((x), __LINE__)

void CheckChoices(CharacterId role) {
  RunPlayer p;
  p.id = role;
  p.deck = GetCharacter(role).deck;
  const auto deck = p.deck;
  EventOffer bridge;
  p.hp = 5;
  CHECK(!bridge.Apply(p, A::kRing, -1) && p.hp == 5 && p.coins == 30);
  p.hp = 6;
  CHECK(bridge.Apply(p, A::kRing, -1) && p.hp == 1 && p.coins == 65);
  CHECK(bridge.Apply(p, A::kHeal, -1) && p.hp == 9 && p.coins == 45);
  p.hp = 48;
  p.coins = 19;
  CHECK(!bridge.Apply(p, A::kHeal, -1) && p.hp == 48 && p.coins == 19);
  p.coins = 20;
  CHECK(bridge.Apply(p, A::kHeal, -1) && p.hp == 50 && p.coins == 0);
  p.coins = 25;
  CHECK(!bridge.Apply(p, A::kHeal, -1) && p.coins == 25);

  EventOffer books;
  books.kind = K::kBooks;
  CHECK(!books.Apply(p, A::kBuy, 0));
  books.cards = RewardCardIds(role);
  books.cards.resize(2);
  CHECK(!books.Apply(p, A::kBuy, 2) && p.coins == 25 && p.deck == deck);
  p.coins = 24;
  CHECK(!books.Apply(p, A::kBuy, 0) && p.coins == 24 && p.deck == deck);
  p.coins = 25;
  CHECK(books.Apply(p, A::kBuy, 1) && p.deck.back() == books.cards[1] && p.coins == 0);
  p.hp = 4;
  CHECK(!books.Apply(p, A::kRemove, 0) && p.hp == 4);
  p.hp = 5;
  CHECK(books.Apply(p, A::kRemove, 0) && p.hp == 1 && p.deck.size() == deck.size());
  CHECK(p.shop_removals == 0);
  EventOffer well;
  well.kind = K::kWell;
  CHECK(well.Apply(p, A::kCollect, -1) && p.coins == 15);
  const int id = p.deck.front();
  CHECK(well.Apply(p, A::kCopy, 0) && p.deck.back() == id && p.deck.size() == deck.size()+1);
  p.deck.assign(6, role == CharacterId::kWarrior ? 4 : 11);
  p.hp = 50;
  CHECK(!well.Apply(p, A::kCopy, 0) && !books.Apply(p, A::kRemove, 0));
  CHECK(!well.Blocked(p, A::kCopy).empty() && !books.Blocked(p, A::kRemove).empty());
  CHECK(!bridge.Apply(p, A::kCollect, -1) && !well.Apply(p, A::kCollect, 1));
  CHECK(well.Apply(p, A::kLeave, -1) && p.coins == 15 && p.hp == 50);
}

void CheckEvents(CharacterId role) {
  auto& run = Run::Get();
  std::set<K> first;
  for (unsigned seed = 1; seed <= 100; ++seed) {
    run.NewGame(role, seed);
    auto trial = run.CreateTowerPreview(Run::Layout::kFixed);
    std::set<K> seen;
    for (int i : {0, 1, 1, 1, 1, 1, 1, 1, 2}) {
      CHECK(trial->CanEnterNode(i));
      if (trial->map()[trial->floor()][i].type != room::kEvent) {
        CHECK(trial->AdvancePreview(i));
        continue;
      }
      trial->ChooseNode(i);
      const auto ticket = trial->room_ticket();
      const auto* offer = trial->event_offer(ticket);
      CHECK(offer && seen.insert(offer->kind).second);
      if (seen.size() == 1) first.insert(offer->kind);
      const auto before = trial->players().front();
      const auto cards = offer->cards;
      trial->ChooseNode(i);
      CHECK(trial->event_offer(ticket) && trial->event_offer(ticket)->cards == cards);
      CHECK(!trial->ResolveEvent(ticket, A::kBuy, 99));
      CHECK(!trial->ConfirmRest(ticket));
      if (offer->kind == K::kBooks) {
        CHECK(cards.size() == 2 && cards[0] != cards[1]);
        auto draft = before;
        CHECK(offer->Apply(draft, A::kBuy, 0));
        CHECK(trial->players()[0].coins == before.coins && trial->players()[0].deck == before.deck);
        CHECK(trial->ResolveEvent(ticket, A::kBuy, 1));
        CHECK(trial->players()[0].coins == before.coins - 25 && trial->players()[0].deck.back() == cards[1]);
      } else {
        CHECK(trial->CompleteEvent(ticket));
        CHECK(trial->players()[0].coins == before.coins && trial->players()[0].hp == before.hp);
      }
      CHECK(!trial->event_offer(ticket) && !trial->ResolveEvent(ticket, A::kBuy, 1));
    }
    CHECK(seen.size() == 3 && run.players()[0].coins == 30 && run.floor() == 0);
  }
  CHECK(first.size() == 3);
}

void CheckRest() {
  RunPlayer odd;
  odd.max_hp = 51;
  odd.hp = 10;
  CHECK(RestAmount(odd) == 11);
  auto& run = Run::Get();
  for (int hp : {20, 48, 50}) {
    run.StartTowerRun(CharacterId::kWarrior, 123, Run::Layout::kFixed);
    run.ChooseNode(0);
    run.EnsureReward();
    run.TakeReward(-1, -1);
    run.ChooseNode(1);
    const auto old = run.room_ticket();
    CHECK(run.CompleteEvent(old));
    run.ChooseNode(1);
    run.EnsureReward();
    run.TakeReward(-1, -1);
    run.SetHp(0, hp);
    run.ChooseNode(1);
    const auto t = run.room_ticket();
    CHECK(!run.ConfirmRest(old) && run.players()[0].hp == hp);
    CHECK(run.ConfirmRest(t) && !run.ConfirmRest(t));
    CHECK(run.players()[0].hp == std::min(50, hp + 10) && run.floor() == 4);
    CHECK(run.players()[0].coins == 60 && run.last_loot().empty());
  }
}
}  // namespace

int main() {
  for (auto role : {CharacterId::kWarrior, CharacterId::kPoisoner}) {
    CheckChoices(role);
    CheckEvents(role);
  }
  CheckRest();
  std::cout << "EventTest passed: 2 roles x 100 seeds, choices, rest and retries\n";
}
