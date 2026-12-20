#include "NetClient.h"

#include <chrono>

#include "Protocol.h"

namespace net {

NetClient::~NetClient() { Stop(); }

bool NetClient::ConnectOnce() {
  socket_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (socket_ == INVALID_SOCKET) return false;

  sockaddr_in address{};
  address.sin_family = AF_INET;
  address.sin_port = htons(static_cast<unsigned short>(port_));
  if (inet_pton(AF_INET, ip_.c_str(), &address.sin_addr) != 1) {
    closesocket(socket_);
    socket_ = INVALID_SOCKET;
    return false;
  }
  if (connect(socket_, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == SOCKET_ERROR) {
    closesocket(socket_);
    socket_ = INVALID_SOCKET;
    return false;
  }
  last_rx_ms_.store(NowMillis());
  ping_sent_ms_.store(0);
  rtt_ms_.store(0);  // 新连接重新测延迟
  return true;
}

bool NetClient::Connect(const std::string& ip, int port) {
  if (!NetInit()) return false;
  Stop();
  ip_ = ip;
  port_ = port;

  // 心跳：接收线程就地回复 PONG 并计算 RTT；畸形消息直接丢弃。
  inbox_.SetFilter([this](const std::string& line) {
    if (line == "PING") {
      SendLine("PONG");
      return true;
    }
    if (line == "PONG") {
      const std::int64_t sent = ping_sent_ms_.load();
      if (sent > 0) rtt_ms_.store(static_cast<int>(NowMillis() - sent));
      return true;
    }
    return !ValidateMessage(line);
  });

  running_.store(true);
  if (!ConnectOnce()) {
    running_.store(false);
    return false;
  }
  connected_.store(true);
  reconnect_attempts_.store(0);
  last_rx_ms_.store(NowMillis());
  thread_ = std::thread(&NetClient::Run, this);
  return true;
}

void NetClient::Run() {
  while (running_.load()) {
    RecvLoop();
    if (!running_.load()) break;

    // 断线后每 1 秒重连一次
    connected_.store(false);
    {
      std::lock_guard<std::mutex> lock(send_mutex_);
      if (socket_ != INVALID_SOCKET) {
        shutdown(socket_, CARDQUEST_SHUT_RDWR);
        closesocket(socket_);
        socket_ = INVALID_SOCKET;
      }
    }
    std::this_thread::sleep_for(std::chrono::seconds(1));
    if (!running_.load()) break;
    if (ConnectOnce()) {
      connected_.store(true);
      reconnect_attempts_.store(0);  // 重连成功，计数归零
      last_rx_ms_.store(NowMillis());
    } else {
      reconnect_attempts_.fetch_add(1);
    }
  }
}

void NetClient::RecvLoop() {
  char data[4096];
  while (running_.load()) {
    int received = recv(socket_, data, sizeof(data), 0);
    if (received <= 0) break;
    // 任何字节都算“主机还活着”，心跳超时据此判断。
    last_rx_ms_.store(NowMillis());
    inbox_.Push(data, received);
  }
}

void NetClient::SendLine(const std::string& line) {
  std::lock_guard<std::mutex> lock(send_mutex_);
  if (socket_ == INVALID_SOCKET) return;
  if (line == "PING") ping_sent_ms_.store(NowMillis());  // 记录发出时刻，用于算 RTT
  const std::string data = line + "\n";
  send(socket_, data.c_str(), static_cast<int>(data.size()), 0);
}

bool NetClient::PollLine(std::string* line) { return inbox_.Poll(line); }

// 心跳超时：只 shutdown，不关闭套接字，交给重连循环处理。
void NetClient::ForceReconnect() {
  std::lock_guard<std::mutex> lock(send_mutex_);
  if (socket_ != INVALID_SOCKET) {
    shutdown(socket_, CARDQUEST_SHUT_RDWR);
  }
}

// [C集成-01] C（刘建韬）：不消费队列，只查看下一条。
bool NetClient::PeekLine(std::string* line) { return inbox_.Peek(line); }

// [C集成-01] C（刘建韬）：只消费匹配前缀的消息。
bool NetClient::TakeLineIf(const std::string& prefix, std::string* line) {
  return inbox_.TakeIf(prefix, line);
}

void NetClient::Stop() {
  running_.store(false);
  {
    std::lock_guard<std::mutex> lock(send_mutex_);
    if (socket_ != INVALID_SOCKET) {
      shutdown(socket_, CARDQUEST_SHUT_RDWR);
      closesocket(socket_);
      socket_ = INVALID_SOCKET;
    }
  }
  if (thread_.joinable()) thread_.join();
  connected_.store(false);
  reconnect_attempts_.store(0);
  last_rx_ms_.store(0);
  ping_sent_ms_.store(0);
  rtt_ms_.store(0);
}

}  // namespace net
