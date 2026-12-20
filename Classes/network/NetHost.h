#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>

#include "NetCommon.h"

namespace net {

// 主机：监听端口，允许一个客户端接入；客户端断线后可以重新接入
class NetHost {
 public:
  NetHost() = default;
  ~NetHost();

  bool Start(int port);
  bool HasClient() const { return connected_.load(); }
  // 是否曾经有客户端接入过，用于区分“等待加入”和“对手掉线”。
  bool EverConnected() const { return ever_connected_.load(); }
  bool ConsumeNewConnection() { return new_connection_.exchange(false); }
  // 上次 Start 是否因为端口被占用而失败，供大厅给出具体提示。
  bool LastBindPortInUse() const { return port_in_use_; }
  // 最近一次收到对端数据的单调时钟毫秒数，用于心跳超时判断。
  std::int64_t LastReceiveMs() const { return last_rx_ms_.load(); }
  // 最近一次 PING/PONG 往返耗时（毫秒），0 表示还没测到。
  int RoundTripMs() const { return rtt_ms_.load(); }
  // 心跳超时：主动断开当前客户端，由接受线程负责关闭并重新 accept。
  void DropClient();

  void SendLine(const std::string& line);
  bool PollLine(std::string* line);
  // [C集成-01] C（刘建韬）：按前缀取消息，供场景交接使用。
  bool PeekLine(std::string* line);
  bool TakeLineIf(const std::string& prefix, std::string* line);
  void Stop();

 private:
  void ThreadMain();
  void RecvLoop();

  SOCKET listen_socket_ = INVALID_SOCKET;
  SOCKET client_socket_ = INVALID_SOCKET;
  std::thread thread_;
  LineBuffer inbox_;
  std::mutex send_mutex_;
  std::atomic<bool> running_{false};
  std::atomic<bool> connected_{false};
  std::atomic<bool> new_connection_{false};
  std::atomic<bool> ever_connected_{false};
  std::atomic<std::int64_t> last_rx_ms_{0};
  std::atomic<std::int64_t> ping_sent_ms_{0};
  std::atomic<int> rtt_ms_{0};
  bool port_in_use_ = false;
};

}  // namespace net
