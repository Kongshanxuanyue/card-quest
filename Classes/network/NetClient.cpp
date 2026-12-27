#include "NetClient.h"

#include <chrono>

#include "Protocol.h"

// [C] C（刘建韬）：客户端实现。所有阻塞/重试都放在工作线程，主线程只读原子状态与非阻塞队列。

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

  // [C集成-08] C（刘建韬）：非阻塞 connect + 2 秒超时并分片等待，
  // 连接不上的主机时不会长时间卡住工作线程，Stop() 也能在 50ms 内退出。
  u_long nonblocking = 1;
  ioctlsocket(socket_, FIONBIO, &nonblocking);

  bool ok = false;
  if (connect(socket_, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0) {
    ok = true;
  } else if (WSAGetLastError() == WSAEWOULDBLOCK) {
    constexpr int kSliceMs = 50;
    constexpr int kTimeoutMs = 2000;
    int waited = 0;
    while (running_.load() && waited < kTimeoutMs) {
      fd_set write_set;
      FD_ZERO(&write_set);
      FD_SET(socket_, &write_set);
      timeval timeout{0, kSliceMs * 1000};
      const int ready = select(static_cast<int>(socket_) + 1, nullptr, &write_set, nullptr, &timeout);
      if (ready > 0) {
        int error = 0;
        int length = sizeof(error);
        ok = getsockopt(socket_, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&error), &length) == 0 &&
             error == 0;
        break;
      }
      if (ready == SOCKET_ERROR) break;
      waited += kSliceMs;
    }
  }

  if (!ok) {
    // 失败时关闭半开 socket，避免每次重试泄漏一个句柄。
    std::lock_guard<std::mutex> lock(send_mutex_);
    if (socket_ != INVALID_SOCKET) {
      closesocket(socket_);
      socket_ = INVALID_SOCKET;
    }
    return false;
  }

  // 收包循环用阻塞 socket，连接成功后恢复默认模式。
  u_long blocking = 0;
  ioctlsocket(socket_, FIONBIO, &blocking);
  last_rx_ms_.store(NowMillis());
  ping_sent_ms_.store(0);
  rtt_ms_.store(0);  // 新连接重新测延迟
  return true;
}

bool NetClient::Connect(const std::string& ip, int port) {
  if (!NetInit()) return false;
  Stop();  // 重复连接前先回收上一次的连接线程与套接字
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

  // [C集成-08] C（刘建韬）：首次连接也放到工作线程，Join 立即返回，
  // 界面用 NetSession::State() 轮询“连接中 / 已连接 / 主机已离开”。
  running_.store(true);
  reconnect_attempts_.store(0);
  connected_.store(false);
  thread_ = std::thread(&NetClient::Run, this);
  return true;
}

void NetClient::Run() {
  // 首次连接：失败就每秒重试，期间界面保持可操作。
  // 重试等待切成 10 个 100ms 小片，Stop() 置位 running_ 后能尽快退出。
  while (running_.load() && !ConnectOnce()) {
    reconnect_attempts_.fetch_add(1);
    for (int i = 0; i < 10 && running_.load(); ++i) {
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
  }
  if (!running_.load()) return;
  connected_.store(true);
  reconnect_attempts_.store(0);
  last_rx_ms_.store(NowMillis());

  while (running_.load()) {
    RecvLoop();
    if (!running_.load()) break;

    // 断线后每 1 秒重连一次；重连成功才把尝试次数归零，供界面区分“连接中/已恢复”。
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
  // 先停线程标志并关闭套接字打断 recv/connect，再 join 线程并清空会话状态。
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
