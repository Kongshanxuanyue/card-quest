#pragma once

// ============================================================================
// 主责：C（联机与平台）
// 说明：UDP 房间发现：主机定时广播房间信息，客户端非阻塞接收并维护带 TTL 的房间表。
//       发现失败（端口占用、广播权限、AP 隔离）静默降级，不影响手动输入 IP 加入。
// ============================================================================

#include <string>
#include <vector>

#include "NetCommon.h"

namespace net {

// 局域网房间信息。port 是 TCP 对战端口，不是 UDP 发现端口。
struct RoomInfo {
  std::string name;
  std::string ip;
  int port = 0;
  int players = 1;
  int max_players = 2;
  float ttl = 0.0f;
};

// 取本机局域网 IPv4，优先非回环地址；取不到时返回 127.0.0.1。
std::string GetLocalIPv4();

// 主机侧：定时向 UDP 广播房间信息。
class RoomBroadcaster {
 public:
  RoomBroadcaster() = default;
  ~RoomBroadcaster();

  bool Start(const std::string& name, int tcp_port, int discovery_port = 9529);
  void SetPlayers(int players) { players_ = players; }
  void Broadcast();
  void Stop();

 private:
  SOCKET socket_ = INVALID_SOCKET;
  std::string name_;
  int tcp_port_ = 0;
  int discovery_port_ = 9529;
  int players_ = 1;
};

// 客户端侧：非阻塞接收房间广播，维护一个短期房间列表。
class RoomBrowser {
 public:
  RoomBrowser() = default;
  ~RoomBrowser();

  bool Start(int discovery_port = 9529);
  // delta 用来让房间条目过期；rooms 返回当前仍然有效的房间。
  void Poll(float delta, std::vector<RoomInfo>* rooms);
  void Stop();

 private:
  SOCKET socket_ = INVALID_SOCKET;
  int discovery_port_ = 9529;
  // 最近收到的房间；ttl 递减到 0 后自动移除。
  std::vector<RoomInfo> rooms_;
};

}  // namespace net
