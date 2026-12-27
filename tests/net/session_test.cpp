#include "network/NetSession.h"
#include "network/NetCommon.h"
#include "TestCheck.h"
#include "NetTestUtil.h"

#include <algorithm>
#include <string>

int main() {
  using net::NetSession;
  net::NetInit();

  // 协议端口常量。
  CHECK(net::kPort == 9527);
  CHECK(net::kAltPort == 9528);

  NetSession& session = NetSession::Get();
  CHECK(session.RecentLog().empty());
  CHECK(!session.Started());
  CHECK(!session.IsHost());
  CHECK(!session.PeerOnline());
  CHECK(!session.LastStartPortInUse());
  CHECK(session.State() == NetSession::LinkState::kStopped);
  CHECK(session.ReconnectAttempts() == 0);
  CHECK(session.LatencyMs() == 0);

  // 诊断日志：写入、时间戳格式、只保留最近 80 条。
  session.LogEvent("unit-test-event");
  const std::string first_log = session.RecentLog();
  CHECK(first_log.find("unit-test-event") != std::string::npos);
  CHECK(first_log.size() >= 10 && first_log[2] == ':' && first_log[5] == ':');
  for (int i = 0; i < 100; ++i) {
    session.LogEvent("old-" + std::to_string(i));
  }
  const std::string log = session.RecentLog();
  CHECK(log.find("unit-test-event") == std::string::npos);
  CHECK(log.find("old-0\n") == std::string::npos);
  CHECK(log.find("old-99\n") != std::string::npos);
  CHECK(std::count(log.begin(), log.end(), '\n') == 80);

  // 主机：在空闲端口启动，状态进入等待对手。
  const int host_port = testnet::FreeTcpPort();
  CHECK(host_port > 0);
  CHECK(session.StartHost(host_port));
  CHECK(session.Started());
  CHECK(session.IsHost());
  CHECK(!session.PeerOnline());
  CHECK(session.State() == NetSession::LinkState::kWaiting);
  CHECK(session.RecentLog().find("StartHost port=" + std::to_string(host_port) + " ok") !=
        std::string::npos);
  session.Close();
  CHECK(!session.Started());
  CHECK(session.State() == NetSession::LinkState::kStopped);
  CHECK(session.RecentLog().find("Close") != std::string::npos);

  // 客户端：连接是异步的，Join 立即返回并进入连接中状态。
  const int closed_port = testnet::FreeTcpPort();
  CHECK(closed_port > 0);
  CHECK(session.Join("127.0.0.1", closed_port));
  CHECK(session.Started());
  CHECK(!session.IsHost());
  const auto join_state = session.State();
  CHECK(join_state == NetSession::LinkState::kConnecting ||
        join_state == NetSession::LinkState::kHostGone);
  CHECK(session.RecentLog().find("Join 127.0.0.1:" + std::to_string(closed_port) +
                                 " started") != std::string::npos);
  session.Close();
  CHECK(!session.Started());
  CHECK(session.State() == NetSession::LinkState::kStopped);

  return 0;
}
