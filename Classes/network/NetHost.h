#pragma once

#include <atomic>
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
  std::atomic<bool> running_{false};
  std::atomic<bool> connected_{false};
  std::atomic<bool> new_connection_{false};
  std::atomic<bool> ever_connected_{false};
};

}  // namespace net
