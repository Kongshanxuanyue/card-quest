#include "BattleNet.h"

#include <cstdlib>

#include "NetCommon.h"
#include "NetSession.h"

namespace net {

void BattleNet::StartHost() {
  mode_ = Mode::kHost;
  NetSession::Get().SendState("BATTLE|0");
}

void BattleNet::StartClient() {
  mode_ = Mode::kClient;
}

bool BattleNet::SendPlay(int hand_index) {
  if (mode_ != Mode::kClient) return false;
  NetSession::Get().Send("PLAY " + std::to_string(hand_index));
  return true;
}

bool BattleNet::SendEnd() {
  if (mode_ != Mode::kClient) return false;
  NetSession::Get().Send("END");
  return true;
}

bool BattleNet::BroadcastState(const std::string& snapshot) {
  if (mode_ != Mode::kHost) return false;
  NetSession::Get().SendState("STATE " + snapshot);
  return true;
}

bool BattleNet::BroadcastResult(bool win, unsigned seed) {
  if (mode_ != Mode::kHost) return false;
  NetSession::Get().SendState("RESULT|" + std::string(win ? "1" : "0") + "|" +
                              std::to_string(seed));
  return true;
}

void BattleNet::Poll() {
  if (!networked()) return;

  std::string line;
  while (NetSession::Get().Poll(&line)) {
    if (mode_ == Mode::kHost) {
      // 主机只接收客户端的操作，战斗结算仍由主机执行。
      if (line.rfind("PLAY ", 0) == 0) {
        if (on_play_) on_play_(1, std::atoi(line.c_str() + 5));
      } else if (line == "END") {
        if (on_end_) on_end_(1);
      }
    } else {
      // 客户端只接收主机的开局和快照。
      if (line.rfind("BATTLE|", 0) == 0) {
        if (on_battle_) on_battle_();
      } else if (line.rfind("STATE ", 0) == 0) {
        if (on_state_) on_state_(line.substr(6));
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

void BattleNet::Reset() {
  mode_ = Mode::kSingle;
  on_play_ = nullptr;
  on_end_ = nullptr;
  on_state_ = nullptr;
  on_battle_ = nullptr;
  on_result_ = nullptr;
}

}  // namespace net
