#include "network/NetSession.h"

#include <cstdint>
#include <ctime>
#include <deque>
#include <mutex>

#include "NetClient.h"
#include "NetCommon.h"
#include "NetHost.h"

namespace net {
namespace {

// 心跳节奏：每 2 秒发一次 PING；6 秒内没收到任何数据就判定对端掉线。
constexpr std::int64_t kHeartbeatIntervalMs = 2000;
constexpr std::int64_t kHeartbeatTimeoutMs = 6000;
// 客户端断开超过这个时间仍连不上，就认为主机已经离开。
constexpr std::int64_t kHostGoneMs = 8000;
// [C集成-09] C（刘建韬）：诊断日志只保留最近 80 条，避免无限增长。
constexpr std::size_t kMaxDiagLines = 80;

std::string ClockText() {
  const std::time_t now = std::time(nullptr);
  std::tm tm{};
#ifdef _WIN32
  localtime_s(&tm, &now);
#else
  localtime_r(&now, &tm);
#endif
  char buffer[16] = {0};
  std::strftime(buffer, sizeof(buffer), "%H:%M:%S", &tm);
  return buffer;
}

}  // namespace

struct NetSession::Impl {
  NetHost host;
  NetClient client;
  bool host_mode = false;
  bool started = false;
  bool host_port_in_use = false;
  std::string last_state;

  // 心跳状态
  bool was_connected = false;
  std::int64_t last_ping_ms = 0;
  // 客户端断线计时：超过阈值判定“主机已离开”。
  std::int64_t disconnected_since_ms = 0;
  bool host_gone = false;

  // [C集成-09] C（刘建韬）：诊断用最近事件日志。
  mutable std::mutex diag_mutex;
  std::deque<std::string> diag_lines;

  bool TransportConnected() const {
    return host_mode ? host.HasClient() : client.IsConnected();
  }

  std::int64_t LastReceiveMs() const {
    return host_mode ? host.LastReceiveMs() : client.LastReceiveMs();
  }

  void SendRaw(const std::string& line) {
    if (host_mode) {
      host.SendLine(line);
    } else {
      client.SendLine(line);
    }
  }

  void ResetHeartbeat() {
    was_connected = TransportConnected();
    last_ping_ms = NowMillis();
    disconnected_since_ms = 0;
    host_gone = false;
  }

  // 心跳：定期发 PING；长时间没有任何数据就主动断开，交给传输层重连。
  void Pump() {
    if (!started) return;
    const bool connected = TransportConnected();
    const std::int64_t now = NowMillis();
    if (!connected) {
      // 客户端断开后开始计时，超过阈值提示“主机已离开”。
      if (!host_mode) {
        if (disconnected_since_ms == 0) disconnected_since_ms = now;
        host_gone = (now - disconnected_since_ms >= kHostGoneMs);
      }
      was_connected = false;
      last_ping_ms = now;
      return;
    }
    disconnected_since_ms = 0;
    host_gone = false;
    if (!was_connected) {
      was_connected = true;
      last_ping_ms = now;
    }
    if (now - LastReceiveMs() > kHeartbeatTimeoutMs) {
      if (host_mode) {
        host.DropClient();
      } else {
        client.ForceReconnect();
      }
      was_connected = false;
      last_ping_ms = now;
      return;
    }
    if (now - last_ping_ms >= kHeartbeatIntervalMs) {
      last_ping_ms = now;
      SendRaw("PING");
    }
  }

  // 主机每次有新连接时补发最后一次状态。
  void HandleNewHostConnection() {
    if (host_mode && host.ConsumeNewConnection() && !last_state.empty()) {
      host.SendLine(last_state);
    }
  }
};

NetSession& NetSession::Get() {
  static NetSession instance;
  return instance;
}

NetSession::NetSession() : impl_(new Impl()) {}

NetSession::~NetSession() = default;

bool NetSession::StartHost(int port) {
  Close();
  impl_->host_mode = true;
  impl_->started = impl_->host.Start(port);
  impl_->host_port_in_use = !impl_->started && impl_->host.LastBindPortInUse();
  impl_->ResetHeartbeat();
  // [C集成-09] C（刘建韬）：记录主机启动与端口占用结果。
  LogEvent(std::string("StartHost port=") + std::to_string(port) +
           (impl_->started ? " ok" : (impl_->host_port_in_use ? " port_in_use" : " failed")));
  return impl_->started;
}

bool NetSession::Join(const std::string& ip, int port) {
  Close();
  impl_->host_mode = false;
  impl_->started = impl_->client.Connect(ip, port);
  impl_->host_port_in_use = false;
  impl_->ResetHeartbeat();
  // [C集成-09] C（刘建韬）：记录客户端开始连接的目标与端口。
  LogEvent(std::string("Join ") + ip + ":" + std::to_string(port) +
           (impl_->started ? " started" : " failed"));
  return impl_->started;
}

// [C集成-09] C（刘建韬）：写入一条带时间戳的诊断日志。
void NetSession::LogEvent(const std::string& text) {
  std::lock_guard<std::mutex> lock(impl_->diag_mutex);
  impl_->diag_lines.push_back(ClockText() + "  " + text);
  while (impl_->diag_lines.size() > kMaxDiagLines) {
    impl_->diag_lines.pop_front();
  }
}

std::string NetSession::RecentLog() const {
  std::lock_guard<std::mutex> lock(impl_->diag_mutex);
  std::string out;
  for (const auto& line : impl_->diag_lines) {
    out += line;
    out += '\n';
  }
  return out;
}

bool NetSession::PeerOnline() const {
  return impl_->host_mode ? impl_->host.HasClient() : impl_->client.IsConnected();
}

bool NetSession::LastStartPortInUse() const { return impl_->host_port_in_use; }

bool NetSession::IsHost() const {
  return impl_->host_mode;
}

bool NetSession::Started() const {
  return impl_->started;
}

NetSession::LinkState NetSession::State() const {
  if (!impl_->started) return LinkState::kStopped;
  if (impl_->host_mode) {
    if (impl_->host.HasClient()) return LinkState::kConnected;
    if (impl_->host.EverConnected()) return LinkState::kPeerOffline;
    return LinkState::kWaiting;
  }
  if (impl_->client.IsConnected()) return LinkState::kConnected;
  if (impl_->host_gone) return LinkState::kHostGone;
  return LinkState::kConnecting;
}

int NetSession::ReconnectAttempts() const {
  if (!impl_->started || impl_->host_mode) return 0;
  return impl_->client.ReconnectAttempts();
}

int NetSession::LatencyMs() const {
  if (!impl_->started) return 0;
  return impl_->host_mode ? impl_->host.RoundTripMs() : impl_->client.RoundTripMs();
}

void NetSession::Send(const std::string& line) {
  if (!impl_->started) return;
  if (impl_->host_mode) {
    impl_->host.SendLine(line);
  } else {
    impl_->client.SendLine(line);
  }
}

void NetSession::SendState(const std::string& line) {
  impl_->last_state = line;
  Send(line);
}

bool NetSession::Poll(std::string* line) {
  if (!impl_->started) return false;
  impl_->Pump();
  impl_->HandleNewHostConnection();
  if (impl_->host_mode) return impl_->host.PollLine(line);
  return impl_->client.PollLine(line);
}

// [C集成-01] C（刘建韬）：只查看队首，主机重连时同样补发最后一次状态。
bool NetSession::Peek(std::string* line) {
  if (!impl_->started) return false;
  impl_->Pump();
  impl_->HandleNewHostConnection();
  if (impl_->host_mode) return impl_->host.PeekLine(line);
  return impl_->client.PeekLine(line);
}

// [C集成-01] C（刘建韬）：只消费匹配前缀的消息，其他消息留给下一个场景。
bool NetSession::TakeIf(const std::string& prefix, std::string* line) {
  if (!impl_->started) return false;
  impl_->Pump();
  impl_->HandleNewHostConnection();
  if (impl_->host_mode) return impl_->host.TakeLineIf(prefix, line);
  return impl_->client.TakeLineIf(prefix, line);
}

void NetSession::Close() {
  // [C集成-09] C（刘建韬）：只有确实在运行时才记关闭日志，避免空关闭刷屏。
  if (impl_->started) LogEvent("Close");
  impl_->host.Stop();
  impl_->client.Stop();
  impl_->started = false;
  impl_->last_state.clear();
  impl_->host_port_in_use = false;
  impl_->was_connected = false;
  impl_->last_ping_ms = 0;
  impl_->disconnected_since_ms = 0;
  impl_->host_gone = false;
}

}  // namespace net
