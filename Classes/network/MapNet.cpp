#include "MapNet.h"

// [C集成-07] C（刘建韬）：VOTE 支持主机与客户端双向推荐。

#include <cstdlib>

#include "NetCommon.h"
#include "NetSession.h"

namespace net {

bool MapNet::SendVote(int node_index) {
  // [C集成-07] C（刘建韬）：联机时主机和客户端都可以推荐路线。
  if (mode_ == Mode::kSingle) return false;
  NetSession::Get().Send("VOTE " + std::to_string(node_index));
  return true;
}

bool MapNet::BroadcastMap(const std::string& serialized_map) {
  if (mode_ != Mode::kHost) return false;
  NetSession::Get().SendState(serialized_map);
  return true;
}

void MapNet::Poll() {
  if (!networked()) return;

  // [C集成-02] C（刘建韬）：只消费地图阶段的消息，STATE/REWARD 留给下一个场景。
  // 队首不是本阶段前缀就 break，不破坏后续消息的先后顺序。
  std::string line;
  while (NetSession::Get().Peek(&line)) {
    if (mode_ == Mode::kHost) {
      if (line.rfind("VOTE ", 0) == 0) {
        NetSession::Get().TakeIf("VOTE ", &line);
        if (on_vote_) on_vote_(std::atoi(line.c_str() + 5));
      } else {
        break;
      }
    } else {
      if (line.rfind("VOTE ", 0) == 0) {
        // [C集成-07] C（刘建韬）：主机也会把推荐发给客户端。
        NetSession::Get().TakeIf("VOTE ", &line);
        if (on_vote_) on_vote_(std::atoi(line.c_str() + 5));
      } else if (line.rfind("MAP|", 0) == 0) {
        NetSession::Get().TakeIf("MAP|", &line);
        if (on_map_) on_map_(line);
      } else if (line.rfind("BATTLE|", 0) == 0) {
        NetSession::Get().TakeIf("BATTLE|", &line);
        if (on_battle_) on_battle_();
      } else if (line.rfind("RESULT|", 0) == 0) {
        // [C集成-07] C（刘建韬）：没有结算处理器时不能消费，留给结算流程。
        if (!on_result_) break;
        NetSession::Get().TakeIf("RESULT|", &line);
        const std::vector<std::string> parts = SplitString(line, '|');
        if (parts.size() >= 3 && on_result_) {
          on_result_(parts[1] == "1",
                     static_cast<unsigned>(std::strtoul(parts[2].c_str(), nullptr, 10)));
        }
      } else {
        break;
      }
    }
  }
}

void MapNet::Reset() {
  mode_ = Mode::kSingle;
  on_vote_ = nullptr;
  on_map_ = nullptr;
  on_battle_ = nullptr;
  on_result_ = nullptr;
}

}  // namespace net
