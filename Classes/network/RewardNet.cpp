#include "RewardNet.h"

// [C集成-07] C（刘建韬）：没有结算处理器时不消费 RESULT，避免吞掉结算消息。

#include <cstdlib>

#include "NetCommon.h"
#include "NetSession.h"

namespace net {

bool RewardNet::SendChoice(int choice_index) {
  if (mode_ != Mode::kClient) return false;
  NetSession::Get().Send("REWARD " + std::to_string(choice_index));
  return true;
}

bool RewardNet::BroadcastReward(const std::string& serialized_reward) {
  if (mode_ != Mode::kHost) return false;
  NetSession::Get().SendState(serialized_reward);
  return true;
}

bool RewardNet::BroadcastResult(bool win, unsigned seed) {
  if (mode_ != Mode::kHost) return false;
  NetSession::Get().SendState("RESULT|" + std::string(win ? "1" : "0") + "|" +
                              std::to_string(seed));
  return true;
}

void RewardNet::Poll() {
  if (!networked()) return;

  // [C集成-02] C（刘建韬）：只消费奖励阶段的消息，MAP/STATE 留给下一层地图。
  // 队首不是本阶段前缀就 break，避免把后续场景的消息提前吃掉。
  std::string line;
  while (NetSession::Get().Peek(&line)) {
    if (mode_ == Mode::kHost) {
      if (line.rfind("REWARD ", 0) == 0) {
        NetSession::Get().TakeIf("REWARD ", &line);
        if (on_choice_) on_choice_(std::atoi(line.c_str() + 7));
      } else {
        break;
      }
    } else {
      if (line.rfind("REWARD|", 0) == 0) {
        NetSession::Get().TakeIf("REWARD|", &line);
        if (on_reward_) on_reward_(line);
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

void RewardNet::Reset() {
  mode_ = Mode::kSingle;
  on_choice_ = nullptr;
  on_reward_ = nullptr;
  on_result_ = nullptr;
}

}  // namespace net
