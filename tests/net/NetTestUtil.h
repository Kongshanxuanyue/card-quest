#pragma once

#include <chrono>
#include <thread>

#include "network/NetCommon.h"

namespace testnet {

// 申请一个当前空闲的 TCP 端口：绑定 0 让系统分配，取到端口后立刻释放。
inline int FreeTcpPort() {
  net::NetInit();
  SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (s == INVALID_SOCKET) return 0;
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  addr.sin_port = 0;
  if (bind(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
    closesocket(s);
    return 0;
  }
  net::SocketLength len = sizeof(addr);
  if (getsockname(s, reinterpret_cast<sockaddr*>(&addr), &len) == SOCKET_ERROR) {
    closesocket(s);
    return 0;
  }
  const int port = ntohs(addr.sin_port);
  closesocket(s);
  return port;
}

inline int FreeUdpPort() {
  net::NetInit();
  SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (s == INVALID_SOCKET) return 0;
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_ANY);
  addr.sin_port = 0;
  if (bind(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
    closesocket(s);
    return 0;
  }
  net::SocketLength len = sizeof(addr);
  if (getsockname(s, reinterpret_cast<sockaddr*>(&addr), &len) == SOCKET_ERROR) {
    closesocket(s);
    return 0;
  }
  const int port = ntohs(addr.sin_port);
  closesocket(s);
  return port;
}

template <typename Predicate>
bool WaitUntil(Predicate predicate, int timeout_ms = 3000) {
  for (int waited = 0; waited < timeout_ms; waited += 10) {
    if (predicate()) return true;
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  return predicate();
}

}  // namespace testnet
