// 独立控制台测试。链接 Run.cpp、EnemyCatalog.cpp 和提供角色数据的 Content.cpp。
#include "world/NodeProtocol.h"
#include "world/RunInternal.h"

#include <cstdlib>
#include <iostream>
#include <map>
#include <set>

using namespace core;

namespace {
void Check(bool ok, int line) {
  if (!ok) {
    std::cerr << "FixedTowerTest failed at line " << line << '\n';
    std::exit(1);
  }
}
#define CHECK(x) Check((x), __LINE__)

void CheckLayout(const TowerMap& map) {
  CHECK(map.size() == 15 && ValidateTower(map));
  std::set<NodeType> kinds;
  int count = 0;
  for (int f = 14; f >= 0; --f) {
    std::cout << f + 1 << "/15";
    for (const auto& node : map[f]) {
      ++count;
      kinds.insert(node.type);
      CHECK(node.enemy_id.empty());
      CHECK((node.type == NodeType::kBoss) == (f == 14));
      std::cout << "  " << node.node_id << ':' << node_protocol::FindRoute(node.type)->token;
    }
    std::cout << '\n';
  }
  CHECK(count == 43 && kinds.size() == 6 && map.back().size() == 1);
  CHECK(!AreMapNodesConnected(map, -1, 0, 0));
  CHECK(!AreMapNodesConnected(map, 14, 0, 0));
  CHECK(!AreMapNodesConnected(map, 0, 1, 0));  // 相邻但没有边
  CHECK(AreMapNodesConnected(map, 13, 2, 0));
}

void CheckPreview(const TowerMap& map) {
  auto& run = Run::Get();
  const auto role = CharacterId::kWarrior;
  // 方案第 3 节的样例路线，按局内 ID 传入，历史以层内下标读取。
  std::vector<int> path;
  for (int id : {1, 4, 7, 9, 12, 15, 18, 21, 24, 28, 31, 34, 36, 39, 42}) {
    CHECK(run.StartMapPreview(role, map, path));
    const int floor = static_cast<int>(path.size());
    CHECK(run.floor() == floor && run.floor_count() == 15);
    CHECK(run.boss_floor() == (floor == 14));
    CHECK(!run.CanEnterNode(-1) && !run.CanEnterNode(static_cast<int>(map[floor].size())));
    CHECK(run.visited_node(floor) == -1 && run.visited_node(-1) == -1);
    for (int f = 0; f < floor; ++f) {
      CHECK(map[f].at(run.visited_node(f)).node_id == path[f]);
    }
    const auto& row = map[floor];
    int index = 0;
    while (index < static_cast<int>(row.size()) && row[index].node_id != id) ++index;
    CHECK(run.CanEnterNode(index));
    run.ChooseNode(index);
    CHECK(run.CurrentEnemy().node_id == id);
    CHECK(run.SerializeMap().empty() && run.EnsureReward().empty());
    path.push_back(id);
  }
  CHECK(!run.StartMapPreview(role, map, path));  // 不存在第 16 层
  CHECK(!run.StartMapPreview(role, map, {1, 3}));
  CHECK(!run.StartMapPreview(role, map, {99}));
  CHECK(run.floor() == 14 && run.CurrentEnemy().node_id == 42);
}

void CheckEveryRoute(const TowerMap& map) {
  auto& run = Run::Get();
  const auto role = CharacterId::kWarrior;
  std::map<int, std::vector<int>> paths;
  for (const auto& node : map.front()) paths[node.node_id] = {node.node_id};
  int edges = 0, blocked = 0;
  for (int f = 0; f + 1 < static_cast<int>(map.size()); ++f) {
    for (int i = 0; i < static_cast<int>(map[f].size()); ++i) {
      const auto& source = map[f][i];
      const auto path = paths.at(source.node_id);
      const std::set<int> targets(source.next_ids.begin(), source.next_ids.end());
      for (int j = 0; j < static_cast<int>(map[f + 1].size()); ++j) {
        const int id = map[f + 1][j].node_id;
        const bool expected = targets.count(id) != 0;
        CHECK(run.StartMapPreview(role, map, path));
        CHECK(AreMapNodesConnected(run.map(), f, i, j) == expected);
        CHECK(run.CanEnterNode(j) == expected);
        run.SetVote(j);
        CHECK(run.vote_node() == (expected ? j : -1));
        run.ChooseNode(j);
        CHECK(run.chosen_node() == (expected ? j : -1));
        CHECK(run.arrived_node() == i && run.visited_node(f + 1) == -1);
        if (!expected) {
          ++blocked;
          continue;
        }
        ++edges;
        paths[id] = path;
        paths[id].push_back(id);
        run.SetVote(-1);
        for (int k = 0; k < static_cast<int>(map[f + 1].size()); ++k) {
          CHECK(!run.CanEnterNode(k));
          run.SetVote(k);
          run.ChooseNode(k);
          CHECK(run.chosen_node() == j && run.vote_node() == j);
        }
      }
    }
  }
  CHECK(paths.size() == 43 && blocked > 0);
  std::cout << "routes: " << edges << " allowed, " << blocked << " blocked\n";
}

void CheckCoopLocks() {
  auto& run = Run::Get();
  run.NewCoopGame(CharacterId::kWarrior, 12345);
  run.SetCharacter(1, CharacterId::kPoisoner);
  run.ChooseNode(0);
  run.CancelFailedBattleStart();
  CHECK(run.CanEnterNode(1));
  run.SetVote(1);
  run.ChooseNode(0);
  CHECK(!run.EnsureReward().empty());
  run.CancelFailedBattleStart();
  run.ChooseNode(1);
  run.SetVote(2);
  CHECK(run.vote_node() == 1 && run.chosen_node() == 0);
  run.TakeReward(-1, -1);
  CHECK(run.vote_node() == -1 && run.chosen_node() == -1);
  const auto snapshot = run.SerializeMap();
  CHECK(run.ApplyMap(snapshot));
  CHECK(run.CanEnterNode(0) && run.CanEnterNode(1) && !run.CanEnterNode(2));
  run.SetVote(1);
  run.SetVote(2);
  CHECK(run.vote_node() == 1);
  run.SetVote(-1);
  CHECK(run.vote_node() == -1);
  for (int f = 1; f < run.floor_count() - 1; ++f) {
    run.ChooseNode(0);
    CHECK(!run.EnsureReward().empty());
    run.TakeReward(-1, -1);
  }
  run.ChooseNode(0);
  CHECK(run.EnsureReward().empty() && run.RollLoot().empty());
  run.SetHp(0, 12);
  run.SetHp(1, 12);
  CHECK(run.chapter_finished() && run.visited_node(7) == 0);
  run.SetVote(0);
  run.ChooseNode(0);
  CHECK(!run.CanEnterNode(0) && run.vote_node() == -1 && run.chosen_node() == -1);
}

void CheckIndependentPreview() {
  auto& run = Run::Get();
  run.NewGame(CharacterId::kWarrior, 12345);
  run.SetHp(0, 31);
  const auto before = run.SerializeMap();
  const auto deck = run.MakeSetups().front().deck;
  auto preview = run.CreateTowerPreview(Run::Layout::kFixed);
  CHECK(preview && preview->floor_count() == 15);
  CHECK(preview->players().front().hp == 31);
  CHECK(!run.AdvancePreview(0));
  CHECK(preview->AdvancePreview(1));
  CHECK(!preview->AdvancePreview(0));  // 节点 1 与下一层节点 3 不连通
  CHECK(preview->floor() == 1 && preview->arrived_node() == 1);
  for (int f = 1; f < 14; ++f) {
    int choice = 0;
    while (choice < 3 && !preview->CanEnterNode(choice)) ++choice;
    CHECK(preview->AdvancePreview(choice));
    CHECK(preview->floor() == f + 1 && preview->visited_node(f) == choice);
  }
  CHECK(preview->boss_floor() && !preview->AdvancePreview(0));
  preview.reset();
  CHECK(run.SerializeMap() == before && run.MakeSetups().front().deck == deck);
  CHECK(run.chosen_node() == -1 && run.CanEnterNode(0));
  run.NewCoopGame(CharacterId::kWarrior, 12345);
  CHECK(!run.CreateTowerPreview());
}

void CheckInvalidLayouts(const TowerMap& map) {
  auto& run = Run::Get();
  const auto role = CharacterId::kWarrior;
  run.NewCoopGame(role, 12345);
  run.SetCharacter(1, CharacterId::kPoisoner);
  const auto before = run.SerializeMap();
  CHECK(run.floor_count() == 8 && !before.empty());
  auto reject = [&](const TowerMap& bad) {
    CHECK(!run.StartMapPreview(role, bad));
    CHECK(run.SerializeMap() == before);
  };
  reject({});
  auto bad = map;
  bad[0][0].node_id = 4;
  reject(bad);
  bad = map;
  bad[0][0].column = 4;
  reject(bad);
  bad = map;
  bad[0][0].next_ids.push_back(999);
  reject(bad);
  bad = map;
  bad[0][0].next_ids = {4};  // 节点 3 失去全部入边
  reject(bad);
  bad = map;
  bad[0][0].next_ids = {3, 3};
  reject(bad);
  bad = map;
  bad[3][0].type = NodeType::kBoss;
  reject(bad);
  bad = map;
  bad.back()[0].next_ids = {0};
  reject(bad);
  CHECK(run.ApplyMap(before) && run.SerializeMap() == before);
}
}  // namespace

int main() {
  const auto map = MakeFixedTower();
  CheckLayout(map);
  CheckPreview(map);
  CheckEveryRoute(map);
  CheckCoopLocks();
  CheckIndependentPreview();
  CheckInvalidLayouts(map);
  std::cout << "PASS fixed tower\n";
}
