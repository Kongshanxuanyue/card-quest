#include "world/RunInternal.h"
#include "network/NetCommon.h"
#include "network/Protocol.h"
#include "TestCheck.h"

#include <string>
#include <vector>

namespace {

std::string WithCoins(const std::string& line, int seat, int coins) {
  auto fields = net::SplitString(line, '|');
  CHECK(fields.size() == 7);
  fields[1] = std::to_string(seat);
  fields[2] = std::to_string(coins);
  std::string out;
  for (std::size_t i = 0; i < fields.size(); ++i) {
    if (i != 0) out += '|';
    out += fields[i];
  }
  return out;
}

std::string ReplaceField(const std::string& line, std::size_t index,
                         const std::string& value) {
  auto fields = net::SplitString(line, '|');
  CHECK(index < fields.size());
  fields[index] = value;
  std::string out;
  for (std::size_t i = 0; i < fields.size(); ++i) {
    if (i != 0) out += '|';
    out += fields[i];
  }
  return out;
}

}  // namespace

int main() {
  using namespace core;
  Run& run = Run::Get();

  // 联机开局：主机先建局，客户端选定角色后加入席位 1。
  run.Reset();
  run.NewCoopGame(CharacterId::kWarrior, 12345);
  run.SetCharacter(1, CharacterId::kPoisoner);
  CHECK(run.cooperative());
  CHECK(run.players().size() == 2);
  CHECK(run.players()[0].coins == kStartingCoins);
  CHECK(run.players()[1].coins == kStartingCoins);

  // ROOM_STATE 序列化与校验。
  const std::string client_state = run.SerializePlayerState(1);
  CHECK(client_state.rfind("ROOM_STATE|1|", 0) == 0);
  CHECK(net::ValidateMessage(client_state));
  const std::size_t deck_size = run.players()[1].deck.size();
  const std::size_t relic_size = run.players()[1].relics.size();

  // 主机合并客户端房间结算结果：铜钱、生命、遗物、牌组按席位更新。
  CHECK(run.ApplyPlayerState(WithCoins(client_state, 1, 77)));
  CHECK(run.players()[1].coins == 77);
  CHECK(run.players()[1].hp == run.players()[1].max_hp);
  CHECK(run.players()[1].deck.size() == deck_size);
  CHECK(run.players()[1].relics.size() == relic_size);
  CHECK(run.players()[0].coins == kStartingCoins);

  // 非法 ROOM_STATE 不修改任何状态。
  CHECK(!run.ApplyPlayerState("ROOM_STATE|2|10|50|50||"));
  CHECK(!run.ApplyPlayerState("ROOM_STATE|1|abc|50|50||"));
  CHECK(!run.ApplyPlayerState("ROOM_STATE|1|10|50|50|bad_relic|"));
  CHECK(!run.ApplyPlayerState("ROOM_STATE|1|10|50|50||999999"));
  CHECK(!run.ApplyPlayerState("ROOM_STATE|1|10|50|50|"));
  CHECK(run.players()[1].coins == 77);

  // 铜钱回归：先让主机席位有 20 铜钱（模拟商店消费后），打完一场普通战后
  // 只增加本场奖励 15，不能按层数重算覆盖成 30 + (0 + 1) * 15。
  CHECK(run.ApplyPlayerState(WithCoins(run.SerializePlayerState(0), 0, 20)));
  CHECK(run.players()[0].coins == 20);

  int battle_index = -1;
  for (int i = 0; i < static_cast<int>(run.map()[0].size()); ++i) {
    if (run.map()[0][static_cast<std::size_t>(i)].type == NodeType::kBattle &&
        run.CanEnterNode(i)) {
      battle_index = i;
      break;
    }
  }
  CHECK(battle_index >= 0);
  run.ChooseNode(battle_index, 0);
  CHECK(run.chosen_node() == battle_index);
  const std::string before_reward_map = run.SerializeMap();
  run.EnsureReward();
  const std::string reward_line = run.SerializeReward();
  CHECK(net::ValidateMessage(reward_line));
  CHECK(net::SplitString(reward_line, '|').size() == 11);
  CHECK(run.players()[0].coins == 20 + kBattleCoins);
  CHECK(run.players()[1].coins == 77 + kBattleCoins);
  run.TakeReward(-1, -1);
  const std::string next_map = run.SerializeMap();
  CHECK(run.floor() == 1);
  CHECK(run.players()[0].coins == 20 + kBattleCoins);
  CHECK(run.players()[1].coins == 77 + kBattleCoins);

  // MAP 玩家段带铜钱，客户端重开后能恢复双方真实余额。
  const std::string map_line = run.SerializeMap();
  CHECK(map_line.rfind("MAP|", 0) == 0);
  CHECK(net::ValidateMessage(map_line));
  const std::string host_segment =
      run.players()[0].name + ";" + std::to_string(run.players()[0].hp) + ";" +
      std::to_string(run.players()[0].max_hp) + ";" +
      std::to_string(20 + kBattleCoins);
  CHECK(map_line.find(host_segment) != std::string::npos);

  run.Reset();
  CHECK(run.ApplyMap(map_line));
  CHECK(run.cooperative());
  CHECK(run.players().size() == 2);
  CHECK(run.floor() == 1);
  CHECK(run.players()[0].coins == 20 + kBattleCoins);
  CHECK(run.players()[1].coins == 77 + kBattleCoins);

  // [C集成-11] 奖励行携带铜钱：客户端 ApplyReward 采用主机结算后的余额，
  // 不再按层数重算，重发幂等，非法铜钱字段整条拒绝。
  run.Reset();
  CHECK(run.ApplyMap(before_reward_map));
  CHECK(run.players()[0].coins == 20);
  CHECK(run.players()[1].coins == 77);
  CHECK(run.ApplyReward(reward_line));
  CHECK(run.players()[0].coins == 20 + kBattleCoins);
  CHECK(run.players()[1].coins == 77 + kBattleCoins);
  CHECK(run.ApplyReward(reward_line));  // 主机重发同一条奖励，不重复加钱
  CHECK(run.players()[0].coins == 20 + kBattleCoins);
  CHECK(run.players()[1].coins == 77 + kBattleCoins);
  const std::string bad_reward = ReplaceField(reward_line, 9, "abc");
  CHECK(!run.ApplyReward(bad_reward));
  CHECK(run.players()[0].coins == 20 + kBattleCoins);
  CHECK(run.players()[1].coins == 77 + kBattleCoins);
  CHECK(run.ApplyMap(next_map));
  CHECK(run.floor() == 1);
  CHECK(run.players()[0].coins == 20 + kBattleCoins);
  CHECK(run.players()[1].coins == 77 + kBattleCoins);

  return 0;
}
