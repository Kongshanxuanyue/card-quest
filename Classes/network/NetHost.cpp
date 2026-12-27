#include "NetHost.h"

#include <cerrno>

#include "Protocol.h"

// [C] C（刘建韬）：主机端实现。线程与 socket 生命周期都收敛在 Start/Stop 和析构中，
// 析构自动调用 Stop()，避免上层忘记关闭导致线程泄漏或端口未释放。

namespace net {

NetHost::~NetHost() { Stop(); }

// 启动监听：失败返回 false，并用 port_in_use_ 区分端口占用与其他错误。
bool NetHost::Start(int port) {
  if (!NetInit()) return false;
  port_in_use_ = false;

  listen_socket_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (listen_socket_ == INVALID_SOCKET) return false;

#ifdef _WIN32
  // Windows 的 SO_REUSEADDR 允许抢占已被占用的端口，改用独占绑定才能正确识别“端口占用”。
  int exclusive = 1;
  setsockopt(listen_socket_, SOL_SOCKET, SO_EXCLUSIVEADDRUSE,
             reinterpret_cast<const char*>(&exclusive), sizeof(exclusive));
#else
  int reuse = 1;
  setsockopt(listen_socket_, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse),
             sizeof(reuse));
#endif

  sockaddr_in address{};
  address.sin_family = AF_INET;
  address.sin_addr.s_addr = INADDR_ANY;
  address.sin_port = htons(static_cast<unsigned short>(port));
  if (bind(listen_socket_, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == SOCKET_ERROR ||
      listen(listen_socket_, 1) == SOCKET_ERROR) {
#ifdef _WIN32
    const int code = WSAGetLastError();
    // Windows 在独占绑定失败时可能报 WSAEADDRINUSE 或 WSAEACCES，两者都视为端口被占用。
    port_in_use_ = (code == WSAEADDRINUSE || code == WSAEACCES);
#else
    port_in_use_ = (errno == EADDRINUSE);
#endif
    closesocket(listen_socket_);
    listen_socket_ = INVALID_SOCKET;
    return false;
  }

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
  ever_connected_.store(false);
  last_rx_ms_.store(0);
  ping_sent_ms_.store(0);
  rtt_ms_.store(0);
  thread_ = std::thread(&NetHost::ThreadMain, this);
  return true;
}

void NetHost::ThreadMain() {
  // 一次只服务一个客户端：RecvLoop 退出后关闭旧连接，再回到 accept 等待对手重连。
  while (running_.load()) {
    sockaddr_in client_address{};
    SocketLength length = sizeof(client_address);
    SOCKET client = accept(listen_socket_, reinterpret_cast<sockaddr*>(&client_address), &length);
    if (client == INVALID_SOCKET) break;

    {
      std::lock_guard<std::mutex> lock(send_mutex_);
      client_socket_ = client;
    }
    // 先刷新时间戳再标记已连接，避免会话层看到“已连接但从未收过数据”而误判超时。
    last_rx_ms_.store(NowMillis());
    ping_sent_ms_.store(0);
    rtt_ms_.store(0);  // 新对手的延迟重新测
    connected_.store(true);
    ever_connected_.store(true);  // 记录曾经接入过，断线后可提示“对手掉线”
    new_connection_.store(true);  // 通知会话层：有新连接（重连时补发状态）
    RecvLoop();
    connected_.store(false);

    {
      std::lock_guard<std::mutex> lock(send_mutex_);
      if (client_socket_ != INVALID_SOCKET) {
        shutdown(client_socket_, CARDQUEST_SHUT_RDWR);
        closesocket(client_socket_);
        client_socket_ = INVALID_SOCKET;
      }
    }
  }
}

void NetHost::RecvLoop() {
  char data[4096];
  while (running_.load()) {
    int received = recv(client_socket_, data, sizeof(data), 0);
    if (received <= 0) break;
    // 任何字节都算“对端还活着”，心跳超时据此判断。
    last_rx_ms_.store(NowMillis());
    inbox_.Push(data, received);
  }
}

void NetHost::SendLine(const std::string& line) {
  // 心跳与业务消息共用同一个 socket，发送前必须持锁串行化；
  // send 失败不在发送路径处理，掉线由心跳超时和 RecvLoop 退出共同发现。
  std::lock_guard<std::mutex> lock(send_mutex_);
  if (client_socket_ == INVALID_SOCKET) return;
  if (line == "PING") ping_sent_ms_.store(NowMillis());  // 记录发出时刻，用于算 RTT
  const std::string data = line + "\n";
  send(client_socket_, data.c_str(), static_cast<int>(data.size()), 0);
}

// 心跳超时：只 shutdown，不关闭套接字，交给接受线程收尾并重新 accept。
void NetHost::DropClient() {
  std::lock_guard<std::mutex> lock(send_mutex_);
  if (client_socket_ != INVALID_SOCKET) {
    shutdown(client_socket_, CARDQUEST_SHUT_RDWR);
  }
}

bool NetHost::PollLine(std::string* line) { return inbox_.Poll(line); }

// [C集成-01] C（刘建韬）：不消费队列，只查看下一条。
bool NetHost::PeekLine(std::string* line) { return inbox_.Peek(line); }

// [C集成-01] C（刘建韬）：只消费匹配前缀的消息。
bool NetHost::TakeLineIf(const std::string& prefix, std::string* line) {
  return inbox_.TakeIf(prefix, line);
}

void NetHost::Stop() {
  // 先置 running_ 为 false，再 shutdown/close 套接字打断 accept 与 recv，
  // 最后 join 接收线程；顺序反过来会让线程卡在阻塞调用上无法退出。
  running_.store(false);
  {
    std::lock_guard<std::mutex> lock(send_mutex_);
    if (client_socket_ != INVALID_SOCKET) {
      shutdown(client_socket_, CARDQUEST_SHUT_RDWR);
      closesocket(client_socket_);
      client_socket_ = INVALID_SOCKET;
    }
  }
  if (listen_socket_ != INVALID_SOCKET) {
    closesocket(listen_socket_);
    listen_socket_ = INVALID_SOCKET;
  }
  if (thread_.joinable()) thread_.join();
  connected_.store(false);
}

}  // namespace net
