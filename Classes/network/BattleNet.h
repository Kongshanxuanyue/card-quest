#pragma once

// ============================================================================
// 主责：C（联机与平台）
// 说明：战斗阶段联机适配层。主机消费 PLAY/END 并广播 STATE/RESULT，
//       客户端发送 PLAY/END 并接收 STATE/RESULT；每帧由 BattleScene 调用 Poll()。
// ============================================================================

#include <functional>
#include <string>
#include <utility>

namespace net {

// BattleScene 的联机适配层：只负责 BATTLE / PLAY / END / STATE / RESULT 的收发。
// A 的 BattleScene 每帧调用 Poll()，再用回调把消息落到 Battle 上。
class BattleNet {
 public:
  enum class Mode { kSingle, kHost, kClient };

  using PlayHandler = std::function<void(int player_index, int hand_index)>;
  using EndHandler = std::function<void(int player_index)>;
  using StateHandler = std::function<void(const std::string& snapshot)>;
  using BattleHandler = std::function<void()>;
  using ResultHandler = std::function<void(bool win, unsigned seed)>;

  void SetMode(Mode mode) { mode_ = mode; }
  Mode mode() const { return mode_; }
  bool networked() const { return mode_ != Mode::kSingle; }
  // 主机固定 0，客户端固定 1。
  int MyPlayerIndex() const { return mode_ == Mode::kClient ? 1 : 0; }

  void SetPlayHandler(PlayHandler handler) { on_play_ = std::move(handler); }
  void SetEndHandler(EndHandler handler) { on_end_ = std::move(handler); }
  void SetStateHandler(StateHandler handler) { on_state_ = std::move(handler); }
  void SetBattleHandler(BattleHandler handler) { on_battle_ = std::move(handler); }
  void SetResultHandler(ResultHandler handler) { on_result_ = std::move(handler); }

  // 主机：广播 BATTLE|0，通知客户端进入战斗。
  // 客户端：只切换模式，等待主机的 BATTLE|0。
  void StartHost();
  void StartClient();

  // 客户端把本地操作发给主机。
  bool SendPlay(int hand_index);
  bool SendEnd();

  // 主机广播战斗快照 / 结果。
  bool BroadcastState(const std::string& snapshot);
  bool BroadcastResult(bool win, unsigned seed);

  // 每帧调用，非阻塞地取完当前消息。
  void Poll();
  void Reset();

 private:
  Mode mode_ = Mode::kSingle;
  PlayHandler on_play_;
  EndHandler on_end_;
  StateHandler on_state_;
  BattleHandler on_battle_;
  ResultHandler on_result_;
};

}  // namespace net
