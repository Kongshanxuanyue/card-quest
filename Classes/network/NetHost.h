#pragma once

// ============================================================================
// 主责：C（联机与平台）
// 说明：TCP 主机端：监听端口、接受单个客户端、接收线程按行入队、掉线后可重新 accept。
//       线程模型：ThreadMain 负责 accept 与 RecvLoop；主线程只调用 SendLine/PollLine；
//       send_mutex_ 保护 client_socket_ 的发送与关闭，Stop() 必须由主线程调用并 join。
// ============================================================================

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

  // listen_socket_ 只在 Start/Stop 中由主线程操作；client_socket_ 由接收线程赋值、
  // 发送与关闭时持 send_mutex_，避免心跳线程和主线程同时写同一个 socket。
  SOCKET listen_socket_ = INVALID_SOCKET;
  SOCKET client_socket_ = INVALID_SOCKET;
  std::thread thread_;
  LineBuffer inbox_;
  std::mutex send_mutex_;
  // 跨线程可见的运行/连接标志与心跳时间戳；ConsumeNewConnection 用 exchange 消费一次性事件。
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
