#include "NetHost.h"

namespace net {

NetHost::~NetHost() { Stop(); }

bool NetHost::Start(int port) {
  if (!NetInit()) return false;

  listen_socket_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (listen_socket_ == INVALID_SOCKET) return false;

  int reuse = 1;
  setsockopt(listen_socket_, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse),
             sizeof(reuse));

  sockaddr_in address{};
  address.sin_family = AF_INET;
  address.sin_addr.s_addr = INADDR_ANY;
  address.sin_port = htons(static_cast<unsigned short>(port));
  if (bind(listen_socket_, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == SOCKET_ERROR ||
      listen(listen_socket_, 1) == SOCKET_ERROR) {
    closesocket(listen_socket_);
    listen_socket_ = INVALID_SOCKET;
    return false;
  }

  running_.store(true);
  ever_connected_.store(false);
  thread_ = std::thread(&NetHost::ThreadMain, this);
  return true;
}

void NetHost::ThreadMain() {
  while (running_.load()) {
    sockaddr_in client_address{};
    SocketLength length = sizeof(client_address);
    SOCKET client = accept(listen_socket_, reinterpret_cast<sockaddr*>(&client_address), &length);
    if (client == INVALID_SOCKET) break;

    client_socket_ = client;
    connected_.store(true);
    ever_connected_.store(true);  // 记录曾经接入过，断线后可提示“对手掉线”
    new_connection_.store(true);  // 通知会话层：有新连接（重连时补发状态）
    RecvLoop();
    connected_.store(false);

    if (client_socket_ != INVALID_SOCKET) {
      shutdown(client_socket_, CARDQUEST_SHUT_RDWR);
      closesocket(client_socket_);
      client_socket_ = INVALID_SOCKET;
    }
  }
}

void NetHost::RecvLoop() {
  char data[4096];
  while (running_.load()) {
    int received = recv(client_socket_, data, sizeof(data), 0);
    if (received <= 0) break;
    inbox_.Push(data, received);
  }
}

void NetHost::SendLine(const std::string& line) {
  if (client_socket_ == INVALID_SOCKET) return;
  const std::string data = line + "\n";
  send(client_socket_, data.c_str(), static_cast<int>(data.size()), 0);
}

bool NetHost::PollLine(std::string* line) { return inbox_.Poll(line); }

// [C集成-01] C（刘建韬）：不消费队列，只查看下一条。
bool NetHost::PeekLine(std::string* line) { return inbox_.Peek(line); }

// [C集成-01] C（刘建韬）：只消费匹配前缀的消息。
bool NetHost::TakeLineIf(const std::string& prefix, std::string* line) {
  return inbox_.TakeIf(prefix, line);
}

void NetHost::Stop() {
  running_.store(false);
  if (client_socket_ != INVALID_SOCKET) {
    shutdown(client_socket_, CARDQUEST_SHUT_RDWR);
    closesocket(client_socket_);
    client_socket_ = INVALID_SOCKET;
  }
  if (listen_socket_ != INVALID_SOCKET) {
    closesocket(listen_socket_);
    listen_socket_ = INVALID_SOCKET;
  }
  if (thread_.joinable()) thread_.join();
  connected_.store(false);
}

}  // namespace net
