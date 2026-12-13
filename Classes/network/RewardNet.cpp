#include "RewardNet.h"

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

  std::string line;
  while (NetSession::Get().Poll(&line)) {
    if (mode_ == Mode::kHost) {
      // 主机等客户端选完，再统一执行 TakeReward。
      if (line.rfind("REWARD ", 0) == 0) {
        if (on_choice_) on_choice_(std::atoi(line.c_str() + 7));
      }
    } else {
      if (line.rfind("REWARD|", 0) == 0) {
        if (on_reward_) on_reward_(line);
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

void RewardNet::Reset() {
  mode_ = Mode::kSingle;
  on_choice_ = nullptr;
  on_reward_ = nullptr;
  on_result_ = nullptr;
}

}  // namespace net
