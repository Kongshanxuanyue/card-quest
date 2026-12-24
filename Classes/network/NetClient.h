#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>

#include "NetCommon.h"

namespace net {

// 客户端：连接主机，断开后自动重连
class NetClient {
 public:
  NetClient() = default;
  ~NetClient();

  // [C集成-08] C（刘建韬）：连接在工作线程内完成并带 2 秒超时，返回 true 表示已开始尝试。
  bool Connect(const std::string& ip, int port);
  bool IsConnected() const { return connected_.load(); }
  // 断线后已经尝试重连的次数，供“正在重连”提示使用。
  int ReconnectAttempts() const { return reconnect_attempts_.load(); }
  // 最近一次收到对端数据的单调时钟毫秒数，用于心跳超时判断。
  std::int64_t LastReceiveMs() const { return last_rx_ms_.load(); }
  // 最近一次 PING/PONG 往返耗时（毫秒），0 表示还没测到。
  int RoundTripMs() const { return rtt_ms_.load(); }
  // 心跳超时：主动断开当前连接，交给重连循环重新连主机。
  void ForceReconnect();

  void SendLine(const std::string& line);
  bool PollLine(std::string* line);
  // [C集成-01] C（刘建韬）：按前缀取消息，供场景交接使用。
  bool PeekLine(std::string* line);
  bool TakeLineIf(const std::string& prefix, std::string* line);
  void Stop();

 private:
  bool ConnectOnce();
  void Run();
  void RecvLoop();

  std::string ip_;
  int port_ = 0;
  SOCKET socket_ = INVALID_SOCKET;
  std::thread thread_;
  std::mutex send_mutex_;
  LineBuffer inbox_;
  std::atomic<bool> running_{false};
  std::atomic<bool> connected_{false};
  std::atomic<int> reconnect_attempts_{0};
  std::atomic<std::int64_t> last_rx_ms_{0};
  std::atomic<std::int64_t> ping_sent_ms_{0};
  std::atomic<int> rtt_ms_{0};
};

}  // namespace net
