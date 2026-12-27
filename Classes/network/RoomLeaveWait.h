#pragma once

// ============================================================================
// 主责：C（联机与平台）
// 说明：房间（商店、事件、休息）离店等待状态机。
//       主机先离店时进入等待；客户端在线时一直等它发 ROOM_STATE，
//       只有客户端掉线后才按 4 秒兜底，避免正常停留时间不同被误判超时。
// ============================================================================

namespace net {

class RoomLeaveWait {
 public:
  static float TimeoutSeconds() { return 4.0f; }

  // 主机自己离开房间，开始等待客户端 ROOM_STATE。
  void Begin() {
    waiting_ = true;
    waited_ = 0.0f;
  }

  // 收到客户端 ROOM_STATE 并合并后，结束本轮等待。
  void Finish() {
    waiting_ = false;
    waited_ = 0.0f;
  }

  bool waiting() const { return waiting_; }

  // 每帧调用；返回 true 表示客户端已掉线且等待超过兜底时间，应广播主机状态继续。
  bool Tick(float delta, bool peer_online) {
    if (!waiting_) return false;
    if (peer_online) {
      waited_ = 0.0f;
      return false;
    }
    waited_ += delta;
    if (waited_ < TimeoutSeconds()) return false;
    waiting_ = false;
    waited_ = 0.0f;
    return true;
  }

 private:
  bool waiting_ = false;
  float waited_ = 0.0f;
};

}  // namespace net
