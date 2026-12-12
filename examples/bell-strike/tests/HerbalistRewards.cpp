#include <algorithm>
#include <cstdio>
#include <set>

#include "../CardTrial.h"
#include "../CoopTrial.h"
#include "content/Battle.h"
#include "content/ContentInternal.h"
#include "world/Run.h"

namespace {
int failures = 0;
void Check(bool ok, const char* name) {
  if (!ok) { std::printf("FAIL: %s\n", name); ++failures; }
}

// 用同一组战斗状态对照不同选择，所有牌都经实际 Play 和 EndTurn 结算。
CardTrial WithCard(int id, int poison) {
  CardTrial t;
  t.BeginEncounter(RelicDemoPlayer(), true, 1789);
  t.relics.clear();
  t.hand = {id};
  t.draw_pile = {7};
  t.poison = poison;
  t.energy = 2;
  return t;
}

void TestCards() {
  auto clean = WithCard(13, 0);
  Check(clean.Play(13) && clean.poison == 2 && clean.hand.empty(), "renew on unpoisoned target");
  auto stacked = WithCard(13, 1);
  Check(stacked.Play(13) && stacked.poison == 3 && stacked.hand == std::vector<int>{7}, "renew on poisoned target");
  auto empty = WithCard(13, 1);
  empty.draw_pile.clear();
  Check(empty.Play(13) && empty.hand.empty() && empty.discard.size() == 1, "empty draw pile");

  for (int hp : {12, 13}) {
    auto burst = WithCard(14, 4);
    burst.target_hp = hp;
    Check(burst.Play(14) && burst.energy == 0 && burst.poison == 0 && burst.target_hp == hp - 12, "burst lethal threshold");
    burst.EndTurn();
    Check(burst.player_hp == (hp == 12 ? 50 : 42), "retaliation after burst");
  }
  auto no_poison = WithCard(14, 0);
  Check(no_poison.Play(14) && no_poison.target_hp == 38, "burst base damage");
  auto invalid = WithCard(14, 4);
  invalid.energy = 1;
  Check(!invalid.Play(14) && invalid.poison == 4 && invalid.energy == 1 && invalid.hand.size() == 1,
        "insufficient energy preserves resources");
  for (int poison : {0, 1, 2, 4}) {
    auto guard = WithCard(15, poison);
    const int spent = std::min(poison, 2);
    Check(guard.Play(15) && guard.block == 4 + 3 * spent && guard.poison == poison - spent, "guard converts at most two layers");
    guard.EndTurn();
    Check(guard.player_hp == 50 - std::max(0, 8 - (4 + 3 * spent)), "guard absorbs advertised attack");
    Check(guard.target_hp == 42 - (poison - spent), "remaining poison still ticks");
  }
  auto basic = WithCard(10, 4);
  Check(basic.Play(10) && basic.target_hp == 33 && basic.energy == 1, "original catalyst");
  auto basic_clean = WithCard(10, 0);
  Check(basic_clean.Play(10) && basic_clean.target_hp == 37, "original catalyst without poison");
}

void TestRewardPool() {
  const auto herbalist = core::CharacterId::kPoisoner;
  const auto warden = core::CharacterId::kWarrior;
  bool grouped = true, repeatable = true, old_warden = true;
  std::set<int> seen;
  std::set<std::vector<std::string>> layouts;
  const std::set<std::string> directions{"叠毒", "引爆", "防守"};
  for (unsigned seed = 0; seed < 100; ++seed) {
    const auto offers = core::TrialRewardOffers(herbalist, seed);
    repeatable &= offers == core::TrialRewardOffers(herbalist, seed);
    std::vector<std::string> layout;
    for (int id : offers) layout.push_back(core::RewardDirectionText(id));
    grouped &= offers.size() == 3 && std::set<std::string>(layout.begin(), layout.end()) == directions;
    layouts.insert(layout);
    seen.insert(offers.begin(), offers.end());
    auto original = core::RewardCardIds(warden);
    std::mt19937 rng(seed);
    std::shuffle(original.begin(), original.end(), rng);
    original.resize(3);
    old_warden &= original == core::TrialRewardOffers(warden, seed);
  }
  Check(grouped, "one poison, one burst, one guard");
  Check(layouts.size() == 6, "all six reward direction layouts across seeds");
  Check(seen == std::set<int>{8,9,10,11,13,14,15}, "all seven eligible choices across seeds");
  Check(repeatable && old_warden, "seed stability and original warden sequence");
  Check(core::RewardCardIds(herbalist) == std::vector<int>({8,9,10,11,12}), "formal pool unchanged");
  Check(core::SelectTrialOffers(herbalist, {}, 1).empty(), "empty reward pool");
  auto fallback = core::SelectTrialOffers(herbalist, {9,11,12}, 4);
  Check(std::set<int>(fallback.begin(), fallback.end()) == std::set<int>{9,11,12}, "missing directions fill without repeats");
  Check(core::SelectTrialOffers(herbalist, {9,9}, 4) == std::vector<int>{9}, "single repeated offer");
}

void TestSignatureCards() {
  for (auto role : {core::CharacterId::kWarrior, core::CharacterId::kPoisoner}) {
    const auto deck = core::TrialCharacter(role).deck;
    const int id = role == core::CharacterId::kWarrior ? 16 : 17;
    Check(deck.size() == 10 && std::count(deck.begin(), deck.end(), id) == 1, "one signature in ten");
    const auto& base = core::GetCharacter(role).deck;
    Check(std::find(base.begin(), base.end(), id) == base.end(), "original team deck preserved");
  }
  for (int shield : {0, 2, 4, 7}) {
    auto trial = WithCard(16, 0);
    trial.block = shield;
    const int spent = std::min(shield, 4);
    const auto expected = trial.Preview(core::GetCard(16));
    Check(expected.damage == 5 + 2 * spent && trial.block == shield, "shield preview is read only");
    Check(trial.Play(16) && trial.block == shield - spent && trial.target_hp == 42 - expected.damage,
          "shield strike matches preview");
  }
  for (int stacks : {0, 1, 2, 4}) {
    auto trial = WithCard(17, stacks);
    Check(trial.Play(17) && trial.poison == (stacks < 2 ? stacks : stacks - 2) &&
          trial.energy == (stacks < 2 ? 1 : 2) && trial.target_hp == 38, "extract exact poison cost");
  }
  auto empty = WithCard(17, 2);
  empty.energy = 0;
  Check(!empty.Play(17) && empty.poison == 2 && empty.hand.size() == 1, "cannot refund before payment");
}

// 用团队接口跑一场只含基础攻击的战斗，核对最新 A 能读到试玩铜钟并完成回合。
void TestTeamBattle() {
  const auto role = core::GetCharacter(core::CharacterId::kWarrior);
  core::PlayerSetup setup{role.id, role.name, 50, 50, {1,1,1,1,1}, {}};
  core::Battle battle;
  battle.Setup({setup}, TrialBell(false).id, 123);
  battle.Start();
  std::string error;
  for (int i = 0; i < 3; ++i) Check(battle.PlayCard(0, 0, &error), "team battle basic attack");
  Check(!battle.PlayCard(0, 0, &error), "team battle energy exhausted");
  Check(battle.EndTurn(0, &error) && battle.PlayCard(0, 0, &error) && battle.win(), "team battle win");
}

// 双方都能对同一座铜钟出牌；先结束的人不能重复行动，也不能替另一人推进回合。
void TestCoopTrial() {
  const auto warden = core::CharacterId::kWarrior;
  const auto herb = core::CharacterId::kPoisoner;
  CoopTrial trial;
  CoopFrame frame;
  // 按大厅实际调用顺序初始化 B 的 Run，验证席位不足时不会偷偷补默认角色。
  auto& run = core::Run::Get();
  run.NewCoopGame(warden, 73);
  Check(!trial.Start(run), "two seats required");
  run.SetCharacter(1, herb);
  Check(trial.Start(run), "start from lobby seats");
  const auto initial = trial.Snapshot();
  Check(frame.Read(initial) && frame.seats[0].name == core::CharacterName(warden) &&
        frame.seats[1].name == core::CharacterName(herb), "lobby roles survive the snapshot");
  Check(!frame.Read("P|incomplete") && frame.hp == 42, "reject partial state atomically");
  Check(!trial.Play(2, 0) && !trial.Play(1, -1) && !trial.Play(0, 5) &&
        trial.Snapshot() == initial, "reject invalid seat or hand index");
  Check(trial.End(0) && !trial.End(0) && !trial.Play(0, 0), "no action after ending");
  Check(frame.Read(trial.Snapshot()) && frame.seats[0].ended && !frame.seats[1].ended &&
        frame.seats[0].hp == 50, "wait before retaliation");
  Check(trial.End(1) && frame.Read(trial.Snapshot()) && frame.seats[0].hp == 42 &&
        frame.seats[1].hp == 42 && !frame.seats[0].ended, "one attack after both end");

  // 寻找起手有滴毒的种子，避免依赖特定标准库实现的洗牌顺序。
  bool tested_poison = false;
  for (unsigned seed = 1; seed <= 50 && !tested_poison; ++seed) {
    run.NewCoopGame(herb, seed);
    run.SetCharacter(1, herb);
    if (!trial.Start(run)) break;
    if (!frame.Read(trial.Snapshot())) break;
    const auto& hand = frame.seats[1].hand;
    const auto poison = std::find(hand.begin(), hand.end(), 9);
    if (poison == hand.end()) continue;
    tested_poison = trial.Play(1, static_cast<int>(poison - hand.begin())) &&
                    trial.End(1) && trial.End(0) && frame.Read(trial.Snapshot()) &&
                    frame.hp == 39 && frame.status == "中毒 2 层";
  }
  Check(tested_poison, "shared poison ticks once per round");
  run.NewCoopGame(warden, 81);
  run.SetCharacter(1, herb);
  Check(trial.Start(run), "restart with new seats");
  for (int turn = 0; turn < 12; ++turn) {
    trial.End(0);
    trial.End(1);
  }
  Check(frame.Read(trial.Snapshot()) && frame.over && !frame.won &&
        !trial.End(0) && !trial.Play(1, 0), "both players down and result locked");
  run.Reset();
}

// 固定首战结束时的生命和种子，分别走拿三种牌和跳过四条路径，对照第二战的整副牌与实际起手。
void TestSecondEncounter() {
  auto player = RelicDemoPlayer();
  player.hp = 31;
  player.relics = {"herb_pouch"};
  const std::vector<int> advanced{13,14,15};
  unsigned seed = 0;
  // 三张奖励的左右位置可变，这里只筛出三张牌都出现的局。
  for (; seed < 1000; ++seed) {
    auto offers = core::TrialRewardOffers(player.id, seed + 1);
    std::sort(offers.begin(), offers.end());
    if (offers == advanced) break;
  }
  Check(seed < 1000, "find a reproducible offer containing the three advanced cards");
  if (seed == 1000) return;
  for (int pick : {-1, 13, 14, 15}) {
    auto next = player;
    if (pick >= 0) next.deck.push_back(pick);
    CardTrial trial;
    trial.BeginEncounter(next, true, seed + 2);
    auto order = next.deck;
    std::mt19937 rng(seed + 2);
    std::shuffle(order.begin(), order.end(), rng);
    const std::vector<int> expected_hand(order.rbegin(), order.rbegin() + 6);
    order.resize(order.size() - 6);
    Check(trial.hand == expected_hand && trial.draw_pile == order && trial.discard.empty(), "normal whole-deck shuffle");
    Check(trial.player_hp == 31 && trial.energy == 3 && trial.Incoming() == 8 && trial.NextIncoming() == 0,
          "carried life, pouch opening and second encounter intent");
    if (pick < 0) {
      Check(trial.hand.size() + trial.draw_pile.size() == 10, "skip keeps ten cards");
      continue;
    }
    Check(trial.hand.size() + trial.draw_pile.size() == 11, "pick gives eleven cards");
    // 百草囊起手六张，十一张牌中其余五张会在第二回合抽完，所以最迟此时可以打出刚拿的奖励。
    if (std::find(trial.hand.begin(), trial.hand.end(), pick) == trial.hand.end()) trial.EndTurn();
    Check(trial.Play(pick) && trial.energy == 3 - core::GetCard(pick).cost, "reward drawn and playable");
    if (pick == 13) Check(trial.poison == 2, "picked renew resolves");
    if (pick == 14) Check(trial.target_hp == 38, "picked burst resolves");
    if (pick == 15) Check(trial.block == 4, "picked guard resolves");
  }
}
}  // 匿名命名空间

int main() {
  TestCards();
  TestRewardPool();
  TestSecondEncounter();
  TestSignatureCards();
  TestTeamBattle();
  TestCoopTrial();
  if (!failures) std::puts("PASS signature cards, rewards, team combat and two-player snapshots");
  return failures ? 1 : 0;
}
