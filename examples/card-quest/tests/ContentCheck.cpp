#include <algorithm>
#include <cstdio>
#include <set>
#include <string>
#include <vector>

#include "Battle.h"
#include "BattleInternal.h"
#include "content/Content.h"
#include "content/ContentInternal.h"
#include "world/Run.h"

namespace {
int failures = 0;

void Check(bool ok, const char* message) {
  if (ok) return;
  if (++failures <= 8) std::printf("FAIL %s\n", message);
}

// 每张入池卡都交给战斗对象实际打出，避免图鉴文字和可用效果脱节。
void CheckCards(const core::CharacterDef& role) {
  using namespace core;
  const auto pool = RewardCardIds(role.id);
  std::set<int> playable(pool.begin(), pool.end());
  Check(playable.size() == pool.size(), "duplicate reward");
  playable.insert(role.deck.begin(), role.deck.end());
  Check(role.deck.size() == 10, "starting size");
  for (int id : playable) {
    Battle battle;
    battle.Setup({{role.id, role.name, 50, 50, {id}, {}}}, "slime", 41);
    battle.Start();
    std::string error;
    Check(battle.PlayCard(0, 0, &error), "unplayable card in pool");
  }
  const auto ids = CharacterCardIds(role.id);
  for (int id : ids) {
    Check(!CardEffectText(GetCard(id)).empty(), "card text");
    Check(IsPlayableCard(id) == (playable.count(id) != 0), "gallery membership");
  }
}

// 对照主机的真实快照，确认客户端看到同一手牌、毒层、回合和生命。
void CheckBattle() {
  using namespace core;
  Battle host, client;
  host.Setup({{CharacterId::kWarrior, "守钟人", 50, 50, {1,1,1,1,1,1}, {"herb_pouch"}},
              {CharacterId::kPoisoner, "雾药师", 50, 50, {9,9,9,9,9}, {"dropper"}}}, "slime", 71);
  host.Start();
  Check(host.GetPlayer(0)->hand().size() == 6, "herb pouch");
  std::string error;
  Check(host.PlayCard(1, 0, &error) && host.GetEnemy()->poison() == 4, "dropper");
  Check(host.EndTurn(1, &error) && !host.EndTurn(1, &error) && host.turn() == 1, "wait for ally");
  Check(host.EndTurn(0, &error) && host.turn() == 2 && host.GetEnemy()->hp() == 26, "turn");
  const auto state = host.Serialize();
  Check(client.ApplySnapshot(state) && client.Serialize() == state, "snapshot round trip");
  Check(!client.ApplySnapshot("P|") && client.Serialize() == state, "invalid snapshot");
}

void CheckRun() {
  using namespace core;
  auto& run = Run::Get();
  for (unsigned seed = 1; seed <= 100; ++seed) {
    run.NewCoopGame(CharacterId::kWarrior, seed);
    run.SetCharacter(1, CharacterId::kPoisoner);
    for (int floor = 0; floor < 3; ++floor) {
      run.ChooseNode(1);
      const auto cards = run.EnsureReward();
      const auto loot = run.RollLoot();
      if (cards.size() != 2 || loot.size() != 2) {
        Check(false, "reward seats");
        return;
      }
      Check(cards[0].size() == 2 && cards[1].size() == 3 && cards == run.EnsureReward(), "reward layout");
      for (const auto& seat : cards) {
        for (int id : seat) Check(IsPlayableCard(id), "inactive reward");
      }
      Check(loot[0].relic == "herb_pouch" &&
            (loot[1].relic == "herb_pouch" || loot[1].relic == "dropper"), "relic pool");
      run.TakeReward(0, -1);
    }
    const auto seats = run.MakeSetups();
    Check(run.boss_floor() && seats[0].deck.size() == 13 && seats[1].deck.size() == 10, "pick and skip");
  }
  run.Reset();
}
}  // 匿名命名空间

int main() {
  for (const auto& role : core::Characters()) CheckCards(role);
  Check(core::Relics().size() == 2 && core::AllRelics().size() == 8, "relic catalog");
  CheckBattle();
  CheckRun();
  if (!failures) std::puts("PASS cards, relics, battle snapshots and 100 chapter seeds");
  return failures ? 1 : 0;
}
