// 链接 B 的 Run、EnemyCatalog 和联调版的 Content、Battle、BattleDeck。
#include "world/RunInternal.h"
#include "world/NodeProtocol.h"
#include "content/Battle.h"
#include "content/Content.h"

#include <cstdlib>
#include <iostream>
#include <set>

using namespace core;
namespace {
void Check(bool ok, int line) {
  if (!ok) {
    std::cerr << "EnemyCatalogTest failed at line " << line << '\n';
    std::exit(1);
  }
}
#define CHECK(x) Check((x), __LINE__)

void CheckBattle(const std::string& id) {
  const auto& def = GetEnemy(id);
  CHECK(def.id == id && def.hp > 0 && !def.pattern.empty());
  Battle battle;
  PlayerSetup player;
  player.name = "tester";
  player.hp = player.max_hp = 200;
  battle.Setup({player}, id, 12345);
  battle.Start();
  CHECK(battle.GetEnemy() && !battle.over());
  for (size_t i = 0; i <= def.pattern.size(); ++i) {
    const auto& action = def.pattern[i % def.pattern.size()];
    CHECK(action.value > 0);
    const std::string label = action.type == IntentType::kAttack ? "攻击 " :
                              action.type == IntentType::kBlock ? "护盾 +" : "力量 +";
    std::string error;
    CHECK(battle.EndTurn(0, &error));
    CHECK(!battle.log().empty());
    CHECK(battle.log().back().find(def.name + " · " + label) == 0);
  }
  std::cout << id << " hp=" << def.hp << " cycle OK\n";
}

void CheckPools() {
  using Ids = std::vector<std::string>;
  const auto normal = NodeType::kBattle;
  const auto elite = room::kElite;
  std::set<std::string> all;
  const int counts[] = {3,3,4,4,4,3,3,4,2,3,2,2,2,0,0};
  for (int level = 1; level <= 15; ++level) {
    CHECK(TowerEnemyPool(level, normal).size() == counts[level-1]);
    const auto elites = TowerEnemyPool(level, elite);
    CHECK(elites.size() == (level == 5 || level == 12 ? 1 : level == 7 || level == 10 ? 2 : 0));
    CHECK(TowerEnemyPool(level, NodeType::kBoss).size() == (level == 15 ? 2 : 0));
  }
  const auto map = MakeFixedTower();
  for (size_t f = 0; f < map.size(); ++f) {
    for (const auto& node : map[f]) {
      auto pool = TowerEnemyPool(static_cast<int>(f) + 1, node.type);
      CHECK(!pool.empty() == (node_protocol::FindRoute(node.type)->scene == node_protocol::Scene::kBattle));
      all.insert(pool.begin(), pool.end());
    }
  }
  CHECK(all.size() == 12);
  for (const auto& id : all) CheckBattle(id);
  CHECK(TowerEnemyPool(1, normal, {"slime", "thief"}) == Ids{"lantern"});
  CHECK(TowerEnemyPool(9, normal, {"rust_doll", "silent_actor"}) == Ids{"rust_doll"});
  CHECK(TowerEnemyPool(7, elite, {"bronze_guard", "bell_envoy"}) == Ids{"bronze_guard"});
  CHECK(TowerEnemyPool(12, elite, {"jailer"}) == Ids{"jailer"});
  CHECK(TowerEnemyPool(0, normal).empty() && TowerEnemyPool(16, NodeType::kBoss).empty());
  CHECK(GetEnemy("missing").hp == 0 && GetEnemy("missing").pattern.empty());
  Battle invalid;
  invalid.Setup({PlayerSetup{}}, "missing", 1);
  invalid.Start();
  CHECK(!invalid.GetEnemy() && invalid.Serialize().empty());
}

void CheckRun() {
  auto& run = Run::Get();
  for (unsigned seed = 1; seed <= 100; ++seed) {
    run.StartTowerRun(CharacterId::kWarrior, seed, Run::Layout::kFixed);
    CHECK(run.SerializeMap().empty());
    std::set<std::string> seen;
    for (int index : {0, 0, 1, 2, 2, 2}) {
      CHECK(run.CanEnterNode(index));
      CHECK(run.map()[run.floor()][index].enemy_id.empty());
      run.ChooseNode(index);
      const auto id = run.CurrentEnemy().enemy_id;
      CHECK(!id.empty());
      if (run.floor() < 3) CHECK(seen.insert(id).second);
      if (run.floor() == 4) CHECK(id == "bronze_guard");
      run.CancelFailedBattleStart();
      run.ChooseNode(index);
      CHECK(run.CurrentEnemy().enemy_id == id);
      CHECK(!run.EnsureReward().empty());
      run.TakeReward(-1, -1);
    }
    CHECK(run.floor() == 6);
  }
}
}  // namespace

int main() {
  CheckPools();
  CheckRun();
  std::cout << "EnemyCatalogTest passed\n";
}
