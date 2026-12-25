// 使用本地联调版 Battle、Content 验证快速模式路线及两种预设的隔离。
#include "world/EventOffer.h"
#include "world/TowerGenerator.h"
#include "content/Battle.h"

#include <cstdlib>
#include <iostream>
#include <sstream>

using namespace core;
namespace {
void Check(bool ok, int line) {
  if (!ok) {
    std::cerr << "QuickTowerTest failed line=" << line << " floor=" << Run::Get().floor()+1 << '\n';
    std::exit(1);
  }
}
#define CHECK(x) Check((x), __LINE__)

void CheckLayout() {
  const auto map = tower::QuickMap();
  CHECK(map.size() == 8 && ValidateTower(map));
  for (int f = 0; f < 8; ++f) {
    const auto& rule = tower::rules[tower::quick_sources[f]-1];
    int last = -1;
    for (const auto& n : map[f]) {
      CHECK(std::find(rule.slots, rule.slots + 4, n.type) != rule.slots + 4);
      CHECK(n.enemy_id.empty());
      bool rest = false;
      for (int id : n.next_ids) {
        CHECK(id >= last);
        last = id;
        const auto& dest = map[f+1][id - map[f+1].front().node_id];
        CHECK(std::abs(n.column - dest.column) <= 1);
        if (n.type == room::kShop || n.type == room::kRest || n.type == room::kElite)
          CHECK(n.type != dest.type);
        rest |= dest.type == room::kRest;
      }
      if (f == 5) CHECK(rest);
    }
  }
}

std::vector<std::string> Split(const std::string& line, char sep) {
  std::istringstream in(line);
  std::vector<std::string> out;
  std::string part;
  while (std::getline(in, part, sep)) out.push_back(part);
  return out;
}

// 通过公开战斗快照选择手牌，优先打出能量允许的伤害、施毒和抽牌卡。
void Fight(Run& run) {
  Battle battle;
  const auto id = run.CurrentEnemy().enemy_id;
  battle.Setup(run.MakeSetups(), id, run.seed() + 97 * run.floor());
  battle.Start();
  CHECK(battle.GetEnemy());
  const auto enemy = Split(Split(battle.Serialize(), '@').at(1), '|');
  CHECK(std::stoi(enemy.at(3)) == GetEnemy(id).hp);
  for (int step = 0; step < 300 && !battle.over(); ++step) {
    const auto fields = Split(Split(battle.Serialize(), '@').front(), '|');
    const auto hand = Split(fields.at(10), ',');
    int pick = -1, score = -1;
    for (int i = 0; i < static_cast<int>(hand.size()); ++i) {
      const auto& c = GetCard(std::stoi(hand[i]));
      if (c.cost > std::stoi(fields[5])) continue;
      const int value = c.damage * c.hits + c.poison * 2 + c.draw * 3 + c.block / 2;
      if (value > score) { score = value; pick = i; }
    }
    std::string error;
    CHECK(pick >= 0 ? battle.PlayCard(0, pick, &error) : battle.EndTurn(0, &error));
  }
  CHECK(battle.over());
  const int hp = std::stoi(Split(battle.Serialize(), '|').at(2));
  std::cout << id << " hp=" << GetEnemy(id).hp << " player=" << hp << '\n';
  CHECK(battle.win());
  run.SetHp(0, hp);
}

void Walk(bool quick, unsigned seed, bool play, std::set<std::string>& bosses) {
  auto& run = Run::Get();
  run.StartTowerRun(CharacterId::kWarrior, seed, quick ? Run::Layout::kQuick : Run::Layout::kSeeded);
  const int levels = quick ? 8 : 15;
  const int sources[] = {1,2,4,5,6,9,14,15};
  const auto& player = run.players().front();
  CHECK(run.quick_mode() == quick && run.floor_count() == levels && run.seed() == seed);
  CHECK(player.hp == player.max_hp && player.coins == 30 && player.shop_removals == 0);
  CHECK(player.relics.empty() && player.deck == GetCharacter(player.id).deck);
  CHECK(!run.chapter_finished() && run.chosen_node() == -1 && run.vote_node() == -1);
  CHECK(run.last_loot().empty() && !run.room_ticket() && run.arrived_node() == -1);
  std::set<NodeType> seen;
  for (int f = 0; f < levels; ++f) {
    const bool top = f == levels-1;
    CHECK(run.floor() == f && run.boss_floor() == top);
    CHECK(run.source_level() == (quick ? sources[f] : f+1));
    int index = quick && !top ? 1 : 0;
    while (index < 4 && !run.CanEnterNode(index)) ++index;
    CHECK(index < 4);
    run.ChooseNode(index);
    const auto ticket = run.room_ticket();
    const auto type = run.current_node_type();
    seen.insert(type);
    if (type == room::kEvent) {
      CHECK(run.CompleteEvent(ticket));
    } else if (type == room::kRest) {
      CHECK(run.ConfirmRest(ticket));
    } else if (type == room::kShop) {
      CHECK(run.shop(ticket) && run.LeaveShop(ticket));
    } else {
      const auto id = run.CurrentEnemy().enemy_id;
      auto pool = TowerEnemyPool(run.source_level(), type);
      const std::string base = quick && top ? id.substr(sizeof("quick_") - 1) : id;
      CHECK(std::find(pool.begin(), pool.end(), base) != pool.end());
      if (top) {
        bosses.insert(id);
        CHECK((id.find("quick_") == 0) == quick);
        CHECK(GetEnemy(id).hp == (base == "mirror" ? (quick ? 60 : 80) : (quick ? 82 : 110)));
      }
      if (play) Fight(run);
      else run.SetHp(0, 45);
      if (!top) {
        CHECK(!run.EnsureReward().empty());
        run.TakeReward(-1, -1);
      }
    }
  }
  if (quick) CHECK(seen.size() == 6);
  CHECK(run.chapter_finished() && run.floor() == levels-1);
}

void CheckSwitch() {
  auto& run = Run::Get();
  run.StartTowerRun(CharacterId::kPoisoner, 1, Run::Layout::kQuick);
  for (int i : {0,0,0}) {
    run.ChooseNode(i);
    run.EnsureReward();
    run.TakeReward(-1, -1);
  }
  run.ChooseNode(0);
  auto old = run.room_ticket();
  CHECK(run.shop(old) && run.RemoveShopCard(old, 0));
  run.StartTowerRun(CharacterId::kWarrior, 12345);
  CHECK(!run.shop(old) && !run.LeaveShop(old));
  run.ChooseNode(0);
  run.EnsureReward();
  run.StartTowerRun(CharacterId::kPoisoner, 1, Run::Layout::kQuick);
  CHECK(run.players()[0].coins == 30 && run.players()[0].shop_removals == 0);
  CHECK(run.last_loot().empty() && run.CanEnterNode(0));
  run.NewGame(CharacterId::kWarrior, 1);
  CHECK(!run.quick_mode() && run.floor_count() == 15 && run.SerializeMap().empty());
}
}  // namespace

int main() {
  CheckLayout();
  CheckSwitch();
  std::set<std::string> bosses;
  for (unsigned seed = 1; seed <= 32; ++seed) {
    Walk(true, seed, false, bosses);
    Walk(false, seed, false, bosses);
  }
  CHECK(bosses.size() == 4);
  Walk(true, kQuickSeed, true, bosses);
  std::cout << "QuickTowerTest passed: 32 switches, 4 boss variants and live battle route\n";
}
