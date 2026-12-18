#include "Discovery.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace net {
namespace {

// 房间广播的协议前缀与字段分隔符，客户端据此解析。
constexpr char kRoomPrefix[] = "CARDQUEST_ROOM";
constexpr char kRoomSeparator = '|';
// 房间条目在收不到新广播后的存活时间（秒）。主机每 1 秒广播一次。
constexpr float kRoomTtl = 3.0f;
constexpr int kMaxPlayers = 2;

}  // namespace

std::string GetLocalIPv4() {
  char hostname[256] = {0};
  if (gethostname(hostname, sizeof(hostname)) != 0) return "127.0.0.1";

  addrinfo hints{};
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM;
  addrinfo* result = nullptr;
  if (getaddrinfo(hostname, nullptr, &hints, &result) != 0) return "127.0.0.1";

  std::string best = "127.0.0.1";
  for (addrinfo* node = result; node != nullptr; node = node->ai_next) {
    auto* address = reinterpret_cast<sockaddr_in*>(node->ai_addr);
    char buffer[INET_ADDRSTRLEN] = {0};
    if (inet_ntop(AF_INET, &address->sin_addr, buffer, sizeof(buffer)) == nullptr) continue;
    std::string ip(buffer);
    if (ip.rfind("127.", 0) == 0) continue;  // 跳过回环地址
    best = ip;
    break;
  }
  freeaddrinfo(result);
  return best;
}

RoomBroadcaster::~RoomBroadcaster() { Stop(); }

bool RoomBroadcaster::Start(const std::string& name, int tcp_port, int discovery_port) {
  if (!NetInit()) return false;
  Stop();

  socket_ = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (socket_ == INVALID_SOCKET) return false;

  int broadcast = 1;
  setsockopt(socket_, SOL_SOCKET, SO_BROADCAST, reinterpret_cast<const char*>(&broadcast),
             sizeof(broadcast));

  name_ = name;
  tcp_port_ = tcp_port;
  discovery_port_ = discovery_port;
  players_ = 1;
  return true;
}

void RoomBroadcaster::Broadcast() {
  if (socket_ == INVALID_SOCKET) return;

  const std::string message = std::string(kRoomPrefix) + kRoomSeparator + name_ + kRoomSeparator +
                              std::to_string(tcp_port_) + kRoomSeparator +
                              std::to_string(players_) + kRoomSeparator +
                              std::to_string(kMaxPlayers);

  sockaddr_in address{};
  address.sin_family = AF_INET;
  address.sin_port = htons(static_cast<unsigned short>(discovery_port_));
  address.sin_addr.s_addr = INADDR_BROADCAST;
  sendto(socket_, message.c_str(), static_cast<int>(message.size()), 0,
         reinterpret_cast<sockaddr*>(&address), sizeof(address));
}

void RoomBroadcaster::Stop() {
  if (socket_ != INVALID_SOCKET) {
    closesocket(socket_);
    socket_ = INVALID_SOCKET;
  }
}

RoomBrowser::~RoomBrowser() { Stop(); }

bool RoomBrowser::Start(int discovery_port) {
  if (!NetInit()) return false;
  Stop();

  socket_ = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (socket_ == INVALID_SOCKET) return false;

  int reuse = 1;
  setsockopt(socket_, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse),
             sizeof(reuse));

  sockaddr_in address{};
  address.sin_family = AF_INET;
  address.sin_addr.s_addr = INADDR_ANY;
  address.sin_port = htons(static_cast<unsigned short>(discovery_port));
  if (bind(socket_, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == SOCKET_ERROR) {
    closesocket(socket_);
    socket_ = INVALID_SOCKET;
    return false;
  }

  discovery_port_ = discovery_port;
  rooms_.clear();
  return true;
}

void RoomBrowser::Poll(float delta, std::vector<RoomInfo>* rooms) {
  // 非阻塞读取：有数据就一次取空，没有就立即返回，不阻塞主线程。
  while (socket_ != INVALID_SOCKET) {
    fd_set read_set;
    FD_ZERO(&read_set);
    FD_SET(socket_, &read_set);
    timeval timeout{0, 0};
    const int ready = select(static_cast<int>(socket_) + 1, &read_set, nullptr, nullptr, &timeout);
    if (ready <= 0) break;

    char buffer[512];
    sockaddr_in from{};
    SocketLength length = sizeof(from);
    const int received = recvfrom(socket_, buffer, sizeof(buffer), 0,
                                  reinterpret_cast<sockaddr*>(&from), &length);
    if (received <= 0) break;

    std::string message(buffer, static_cast<size_t>(received));
    // 兼容发送端可能追加的换行。
    while (!message.empty() && (message.back() == '\n' || message.back() == '\r')) {
      message.pop_back();
    }

    const std::vector<std::string> parts = SplitString(message, kRoomSeparator);
    if (parts.size() < 5 || parts[0] != kRoomPrefix) continue;

    char ip_buffer[INET_ADDRSTRLEN] = {0};
    if (inet_ntop(AF_INET, &from.sin_addr, ip_buffer, sizeof(ip_buffer)) == nullptr) continue;

    RoomInfo info;
    info.name = parts[1];
    info.ip = ip_buffer;  // 用数据报源地址作为主机 IP，无需玩家手输
    info.port = std::atoi(parts[2].c_str());
    info.players = std::atoi(parts[3].c_str());
    info.max_players = std::atoi(parts[4].c_str());
    info.ttl = kRoomTtl;

    bool updated = false;
    for (RoomInfo& room : rooms_) {
      if (room.ip == info.ip && room.port == info.port) {
        room = info;
        updated = true;
        break;
      }
    }
    if (!updated) rooms_.push_back(info);
  }

  // 每帧衰减 ttl，过期房间自动消失。
  for (RoomInfo& room : rooms_) room.ttl -= delta;
  rooms_.erase(std::remove_if(rooms_.begin(), rooms_.end(),
                              [](const RoomInfo& room) { return room.ttl <= 0.0f; }),
               rooms_.end());

  if (rooms != nullptr) *rooms = rooms_;
}

void RoomBrowser::Stop() {
  if (socket_ != INVALID_SOCKET) {
    closesocket(socket_);
    socket_ = INVALID_SOCKET;
  }
  rooms_.clear();
}

}  // namespace net
