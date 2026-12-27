#include "network/RoomLeaveWait.h"
#include "network/NetCommon.h"
#include "world/RunInternal.h"
#include "TestCheck.h"

#include <string>
#include <vector>

namespace {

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

std::string AppendCard(const std::string& line, const std::string& card) {
  auto fields = net::SplitString(line, '|');
  CHECK(fields.size() == 7);
  if (fields[6].empty()) {
    fields[6] = card;
  } else {
    fields[6] += "," + card;
  }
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

  // 一、离店等待状态机：客户端在线时一直等，不按 4 秒误判超时。
  {
    net::RoomLeaveWait wait;
    CHECK(!wait.waiting());
    CHECK(!wait.Tick(10.0f, true));
    CHECK(!wait.Tick(10.0f, false));

    wait.Begin();
    CHECK(wait.waiting());
    // 复现日志：房主先离店，客机仍在房间停留约 12.4 秒。
    CHECK(!wait.Tick(4.0f, true));
    CHECK(!wait.Tick(8.4f, true));
    CHECK(wait.waiting());
    wait.Finish();
    CHECK(!wait.waiting());
    CHECK(!wait.Tick(4.0f, false));

    // 客户端掉线后才用 4 秒兜底。
    wait.Begin();
    CHECK(!wait.Tick(2.0f, false));
    CHECK(!wait.Tick(1.9f, false));
    CHECK(wait.Tick(0.2f, false));
    CHECK(!wait.waiting());
    CHECK(!wait.Tick(5.0f, false));

    // 掉线期间重连会清零兜底计时。
    wait.Begin();
    CHECK(!wait.Tick(3.0f, false));
    CHECK(!wait.Tick(0.5f, true));
    CHECK(!wait.Tick(3.5f, false));
    CHECK(wait.Tick(0.6f, false));
  }

  // 二、完整场景：房主先离店等待，客机延迟离店后合并购买结果，不再广播旧 MAP。
  Run& host = Run::Get();
  host.Reset();
  host.NewCoopGame(CharacterId::kWarrior, 12345);
  host.SetCharacter(1, CharacterId::kPoisoner);
  // 模拟前两层战斗后双方各有 60 铜钱、客机牌组为初始 5 张（桩数据）。
  host.ApplyPlayerState(ReplaceField(host.SerializePlayerState(0), 2, "60"));
  host.ApplyPlayerState(ReplaceField(host.SerializePlayerState(1), 2, "60"));
  const std::string stale_map = host.SerializeMap();
  CHECK(host.players()[1].coins == 60);

  // 客机侧：先建立地图，再模拟在商店购买（5 铜钱、牌组多一张）。
  host.Reset();
  CHECK(host.ApplyMap(stale_map));
  std::string client_state = ReplaceField(host.SerializePlayerState(1), 2, "5");
  client_state = AppendCard(client_state, "1");
  CHECK(host.ApplyPlayerState(client_state));
  CHECK(host.players()[1].coins == 5);
  CHECK(host.players()[1].deck.size() == 6);
  const std::string client_room_state = host.SerializePlayerState(1);

  // 房主侧重新建立同一局，客机仍留在房间 12.4 秒。
  host.Reset();
  CHECK(host.ApplyMap(stale_map));
  net::RoomLeaveWait wait;
  wait.Begin();
  CHECK(!wait.Tick(4.0f, true));
  CHECK(!wait.Tick(8.4f, true));
  CHECK(wait.waiting());
  // 在线等待期间不应广播旧 MAP；客机离店后房主合并 ROOM_STATE 并广播新 MAP。
  CHECK(host.ApplyPlayerState(client_room_state));
  wait.Finish();
  CHECK(!wait.waiting());
  CHECK(host.players()[1].coins == 5);
  CHECK(host.players()[1].deck.size() == 6);
  const std::string merged_map = host.SerializeMap();
  CHECK(merged_map != stale_map);

  // 客机离店后应用合并后的 MAP：铜钱与牌组都应保留购买结果。
  host.Reset();
  CHECK(host.ApplyMap(stale_map));
  CHECK(host.ApplyPlayerState(client_room_state));  // 客机本地购买状态
  CHECK(host.ApplyMap(merged_map));                 // 主机合并后的新地图
  CHECK(host.players()[1].coins == 5);
  CHECK(host.players()[1].deck.size() == 6);

  // 若客户端真正掉线，掉线满 4 秒才允许兜底推进。
  wait.Begin();
  CHECK(!wait.Tick(3.9f, false));
  CHECK(wait.Tick(0.2f, false));

  return 0;
}
