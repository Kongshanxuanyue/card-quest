#include "MapNet.h"

#include <cstdlib>

#include "NetCommon.h"
#include "NetSession.h"

namespace net {

bool MapNet::SendVote(int node_index) {
  if (mode_ != Mode::kClient) return false;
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

  std::string line;
  while (NetSession::Get().Poll(&line)) {
    if (mode_ == Mode::kHost) {
      // 主机只接收客户端的举手选点，真正进入哪个节点仍由主机决定。
      if (line.rfind("VOTE ", 0) == 0) {
        if (on_vote_) on_vote_(std::atoi(line.c_str() + 5));
      }
    } else {
      if (line.rfind("MAP|", 0) == 0) {
        if (on_map_) on_map_(line);
      } else if (line.rfind("BATTLE|", 0) == 0) {
        // 主机在地图上选完节点后广播 BATTLE，客户端从这里进入战斗。
        if (on_battle_) on_battle_();
      } else if (line.rfind("RESULT|", 0) == 0) {
        const std::vector<std::string> parts = SplitString(line, '|');
        if (parts.size() >= 3 && on_result_) {
          on_result_(parts[1] == "1",
                     static_cast<unsigned>(std::strtoul(parts[2].c_str(), nullptr, 10)));
        }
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
