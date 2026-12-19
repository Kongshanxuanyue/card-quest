// 与 FixedTowerTest 使用相同链接方式。独立检查生成结果，不复用生成器的验收判断。
#include "world/TowerGenerator.h"
#include "world/EventOffer.h"

#include <cstdlib>
#include <iostream>
#include <sstream>

using namespace core;
namespace {
unsigned current = 0;
void Check(bool ok, int line) {
  if (!ok) {
    std::cerr << "RandomTowerTest failed, seed=" << current << " line=" << line << '\n';
    std::exit(1);
  }
}
#define CHECK(x) Check((x), __LINE__)

std::string LayoutKey(const TowerMap& map) {
  std::ostringstream out;
  for (const auto& row : map) {
    out << '/';
    for (const auto& n : row) {
      out << n.node_id << ':' << n.column << ':' << int(n.type) << '>';
      for (int id : n.next_ids) out << id << ',';
      out << ';';
    }
  }
  return out.str();
}

void CheckMap(const TowerMap& map) {
  CHECK(map.size() == 15 && map.back().size() == 1 && map.back()[0].type == NodeType::kBoss);
  std::set<int> ids, fromStart, toBoss;
  std::set<std::vector<int>> starts;
  unsigned shops = 0;
  unsigned sources[64] = {};
  unsigned counts[64] = {};
  for (size_t i = 0; i < map.front().size(); ++i) {
    const auto& n = map.front()[i];
    CHECK(n.type == NodeType::kBattle && starts.insert(n.next_ids).second);
    fromStart.insert(n.node_id);
    sources[n.node_id] = 1u << i;
    counts[n.node_id] = 1;
  }
  bool firstElite = false, fifthShop = false;
  for (int f = 0; f < 15; ++f) {
    const auto& row = map[f];
    if (f < 14) CHECK(row.size() >= 2 && row.size() <= 4);
    int last = -1;
    for (const auto& n : row) {
      CHECK(n.node_id >= 0 && n.node_id < 64 && ids.insert(n.node_id).second);
      CHECK(n.enemy_id.empty() && fromStart.count(n.node_id));
      CHECK((n.type == NodeType::kBoss) == (f == 14));
      if (n.type == room::kShop && f >= 2 && f <= 4) shops |= sources[n.node_id];
      if (f == 4 && n.type == room::kElite) firstElite = true;
      if (f == 4 && n.type == room::kShop) fifthShop = true;
      if (n.type == room::kElite || n.type == NodeType::kBattle || n.type == NodeType::kBoss)
        CHECK(!TowerEnemyPool(f+1, n.type).empty());
      if (f == 14) { CHECK(n.next_ids.empty()); continue; }
      bool rest = false;
      int edges = 0;
      const int previous = last;
      for (const auto& dest : map[f+1]) {
        if (!std::count(n.next_ids.begin(), n.next_ids.end(), dest.node_id)) continue;
        CHECK(dest.node_id >= 0 && dest.node_id < 64);
        const int col = f == 13 ? 1 : dest.column;
        CHECK(col >= previous && std::abs(n.column - col) <= 1);
        last = std::max(last, col);
        if (n.type == room::kShop || n.type == room::kRest || n.type == room::kElite)
          CHECK(n.type != dest.type);
        rest |= dest.type == room::kRest;
        fromStart.insert(dest.node_id);
        sources[dest.node_id] |= sources[n.node_id];
        counts[dest.node_id] |= counts[n.node_id] << (dest.type == room::kElite ? 1 : 0);
        ++edges;
      }
      CHECK(edges && edges == static_cast<int>(n.next_ids.size()));
      if (f == 12) CHECK(rest);
    }
  }
  CHECK(firstElite && fifthShop && shops == (1u << map.front().size()) - 1);
  const int boss = map.back()[0].node_id;
  CHECK((counts[boss] & 1u) && (counts[boss] & ~3u));
  toBoss.insert(boss);
  for (int f = 13; f >= 0; --f)
    for (const auto& n : map[f])
      for (int id : n.next_ids)
        if (toBoss.count(id)) toBoss.insert(n.node_id);
  CHECK(fromStart == ids && toBoss == ids);
}

// 每层优先走尚未见过的房间。对照组额外读取地图、牌组和预览，反复查询商品和奖励。
std::string Replay(unsigned seed, bool inspect, std::set<NodeType>& seen) {
  auto& run = Run::Get();
  run.StartTowerRun(CharacterId::kWarrior, seed);
  CHECK(run.seed() == seed && run.tower_version() == kTowerVersion);
  std::ostringstream trace;
  trace << LayoutKey(run.map());
  std::set<NodeType> visited;
  for (int f = 0; f < 15; ++f) {
    CHECK(run.floor() == f);
    const auto& row = run.map()[f];
    int pick = -1;
    for (int i = 0; i < static_cast<int>(row.size()); ++i) {
      if (!run.CanEnterNode(i)) continue;
      if (pick < 0 || (!visited.count(row[i].type) && visited.count(row[pick].type))) pick = i;
    }
    CHECK(pick >= 0);
    if (inspect) {
      const auto before = LayoutKey(run.map());
      for (int j = 0; j < 3; ++j) {
        CHECK(!run.MakeSetups().front().deck.empty());
        CHECK(LayoutKey(run.map()) == before);
        for (const auto& n : row) PreviewPayout(run.players().front(), n.type);
      }
    }
    run.ChooseNode(pick);
    const auto ticket = run.room_ticket();
    const auto t = run.current_node_type();
    visited.insert(t);
    seen.insert(t);
    trace << "|" << pick << '/';
    if (t == room::kShop) {
      if (inspect) CHECK(run.shop(ticket));
      for (const auto& item : run.shop(ticket)->items)
        trace << item.card << ':' << item.relic << ':' << item.price << ',';
      CHECK(run.LeaveShop(ticket));
    } else if (t == room::kEvent) {
      if (inspect) CHECK(run.event_offer(ticket));
      trace << int(run.event_offer(ticket)->kind);
      for (int id : run.event_offer(ticket)->cards) trace << ':' << id;
      CHECK(run.CompleteEvent(ticket));
    } else if (t == room::kRest) {
      CHECK(run.ConfirmRest(ticket));
    } else {
      trace << run.CurrentEnemy().enemy_id;
      CHECK(!run.CurrentEnemy().enemy_id.empty());
      run.SetHp(0, 45);
      if (t != NodeType::kBoss) {
        if (inspect) { run.RollLoot(); run.EnsureReward(); }
        run.EnsureReward();
        trace << run.SerializeReward() << ':' << run.players().front().coins;
        run.TakeReward(-1, -1);
      }
    }
  }
  CHECK(run.chapter_finished());
  return trace.str();
}
}  // namespace

int main() {
  bool fallback = false;
  int attempts = 0;
  const auto fixed = tower::Generate(12345, fallback, [&](const TowerMap&) {
    ++attempts;
    return false;
  });
  CHECK(fallback && attempts == 32 && LayoutKey(fixed) == LayoutKey(MakeFixedTower()));
  CheckMap(fixed);
  CHECK(tower::Valid(fixed));
  int fallbacks = 0;
  std::set<std::string> layouts;
  for (current = 1; current <= 1000; ++current) {
    const auto map = tower::Generate(current, fallback, tower::Valid);
    CheckMap(map);
    layouts.insert(LayoutKey(map));
    if (fallback) ++fallbacks;
  }
  std::cout << "1000 seeds, unique=" << layouts.size() << " fallback=" << fallbacks << std::endl;
  CHECK(layouts.size() > 990);
  std::set<NodeType> seen;
  for (unsigned seed : {12345u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u}) {
    current = seed;
    const auto baseline = Replay(seed, false, seen);
    CHECK(baseline == Replay(seed, true, seen));
    if (seed == 12345u) std::cout << "seed=12345 replay types=" << seen.size() << '\n';
    auto& run = Run::Get();
    const auto layout = LayoutKey(run.map());
    run.NewGame(CharacterId::kWarrior, seed);
    CHECK(run.floor_count() == 15 && LayoutKey(run.map()) == layout);
    auto preview = run.CreateTowerPreview();
    CHECK(preview && preview->seed() == seed && LayoutKey(preview->map()) == layout);
  }
  CHECK(seen.size() == 6);
  std::cout << "RandomTowerTest passed: replay, early shops, paths, forced fallback\n";
}
