#include "network/NetHost.h"
#include "network/NetClient.h"
#include "network/NetCommon.h"
#include "TestCheck.h"
#include "NetTestUtil.h"

#include <string>

namespace {

template <typename Poll>
bool WaitLine(Poll poll, const std::string& expected) {
  return testnet::WaitUntil([&] {
    std::string line;
    if (!poll(&line)) return false;
    CHECK(line == expected);
    return true;
  }, 2000);
}

}  // namespace

int main() {
  net::NetInit();
  const int port = testnet::FreeTcpPort();
  CHECK(port > 0);

  // 端口占用检测：同一端口第二个主机应失败并报告占用。
  net::NetHost first;
  CHECK(first.Start(port));
  net::NetHost second;
  CHECK(!second.Start(port));
  CHECK(second.LastBindPortInUse());
  second.Stop();
  first.Stop();

  // 回环连接与消息收发。
  net::NetHost host;
  CHECK(host.Start(port));
  net::NetClient client;
  CHECK(client.Connect("127.0.0.1", port));
  CHECK(testnet::WaitUntil([&] {
    return host.HasClient() && client.IsConnected();
  }, 3000));

  client.SendLine("CHAR 1");
  CHECK(WaitLine([&](std::string* line) { return host.PollLine(line); }, "CHAR 1"));
  host.SendLine("START");
  CHECK(WaitLine([&](std::string* line) { return client.PollLine(line); }, "START"));

  // 非法消息被接收线程丢弃；PING/PONG 在接收线程内部消费，不进入业务队列。
  client.SendLine("BAD_MESSAGE");
  client.SendLine("PING");
  host.SendLine("MAP|ok");
  CHECK(WaitLine([&](std::string* line) { return client.PollLine(line); }, "MAP|ok"));
  client.SendLine("END");
  CHECK(WaitLine([&](std::string* line) { return host.PollLine(line); }, "END"));
  host.SendLine("STATE x");
  CHECK(WaitLine([&](std::string* line) { return client.PollLine(line); }, "STATE x"));
  std::string leftover;
  CHECK(!client.PollLine(&leftover));
  CHECK(!host.PollLine(&leftover));

  client.Stop();
  host.Stop();

  // 连接失败时后台线程持续重试，界面线程不被阻塞。
  net::NetClient dead;
  const int closed_port = testnet::FreeTcpPort();
  CHECK(closed_port > 0);
  CHECK(dead.Connect("127.0.0.1", closed_port));
  CHECK(testnet::WaitUntil([&] { return dead.ReconnectAttempts() >= 1; }, 2500));
  CHECK(!dead.IsConnected());
  dead.Stop();

  return 0;
}
