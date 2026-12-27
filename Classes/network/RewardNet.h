#pragma once

// ============================================================================
// 主责：C（联机与平台）
// 说明：奖励/结算阶段联机适配层。主机广播 REWARD/RESULT 并接收选择，
//       客户端发送选择并接收 REWARD/RESULT；每帧由奖励页/结算页调用 Poll()。
// ============================================================================

#include <functional>
#include <string>
#include <utility>

namespace net {

// RewardScene 的联机适配层：主机广播 REWARD / RESULT，客户端发送选择并接收奖励。
class RewardNet {
 public:
  enum class Mode { kSingle, kHost, kClient };

  using ChoiceHandler = std::function<void(int choice_index)>;
  using RewardHandler = std::function<void(const std::string& line)>;
  using ResultHandler = std::function<void(bool win, unsigned seed)>;

  void SetMode(Mode mode) { mode_ = mode; }
  Mode mode() const { return mode_; }
  bool networked() const { return mode_ != Mode::kSingle; }

  void SetChoiceHandler(ChoiceHandler handler) { on_choice_ = std::move(handler); }
  void SetRewardHandler(RewardHandler handler) { on_reward_ = std::move(handler); }
  void SetResultHandler(ResultHandler handler) { on_result_ = std::move(handler); }

  // 客户端：把选牌结果发给主机；-1 表示跳过。
  bool SendChoice(int choice_index);
  // 主机：广播 Run::SerializeReward() 生成的整行 REWARD|...
  bool BroadcastReward(const std::string& serialized_reward);
  // 主机：广播 RESULT|1|seed 或 RESULT|0|seed。
  bool BroadcastResult(bool win, unsigned seed);

  // 每帧调用，非阻塞地取完当前消息。
  void Poll();
  void Reset();

 private:
  Mode mode_ = Mode::kSingle;
  ChoiceHandler on_choice_;
  RewardHandler on_reward_;
  ResultHandler on_result_;
};

}  // namespace net
