#include "BattleNet.h"

// [C集成-07] C（刘建韬）：没有结算处理器时不消费 RESULT，避免吞掉结算消息。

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

  // [C集成-02] C（刘建韬）：只消费战斗阶段的消息，REWARD/MAP 留给后面的场景。
  std::string line;
  while (NetSession::Get().Peek(&line)) {
    if (mode_ == Mode::kHost) {
      if (line.rfind("PLAY ", 0) == 0) {
        NetSession::Get().TakeIf("PLAY ", &line);
        if (on_play_) on_play_(1, std::atoi(line.c_str() + 5));
      } else if (line == "END") {
        NetSession::Get().TakeIf("END", &line);
        if (on_end_) on_end_(1);
      } else {
        break;
      }
    } else {
      if (line.rfind("STATE ", 0) == 0) {
        NetSession::Get().TakeIf("STATE ", &line);
        if (on_state_) on_state_(line.substr(6));
      } else if (line.rfind("RESULT|", 0) == 0) {
        // [C集成-07] C（刘建韬）：没有结算处理器时不能消费，留给结算流程。
        // 适配层只按前缀取自己的消息，遇到其他阶段消息立即 break，保证顺序不被打乱。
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

void BattleNet::Reset() {
  mode_ = Mode::kSingle;
  on_play_ = nullptr;
  on_end_ = nullptr;
  on_state_ = nullptr;
  on_battle_ = nullptr;
  on_result_ = nullptr;
}

}  // namespace net
