#include "network/Discovery.h"
#include "network/NetCommon.h"
#include "TestCheck.h"
#include "NetTestUtil.h"

#include <string>
#include <vector>

int main() {
  net::NetInit();

  // 本机 IP 取不到真实网卡时退回 127.0.0.1，但不能为空或带空格。
  const std::string ip = net::GetLocalIPv4();
  CHECK(!ip.empty());
  CHECK(ip.find(' ') == std::string::npos);
  CHECK(ip.find('\t') == std::string::npos);

  const int udp_port = testnet::FreeUdpPort();
  CHECK(udp_port > 0);

  net::RoomBrowser browser;
  CHECK(browser.Start(udp_port));
  std::vector<net::RoomInfo> rooms;
  browser.Poll(0.1f, &rooms);
  CHECK(rooms.empty());

  // 广播与浏览：同一台机器上应能收到房间名、端口和人数。
  net::RoomBroadcaster broadcaster;
  CHECK(broadcaster.Start("测试房间", 19527, udp_port));
  broadcaster.SetPlayers(2);
  broadcaster.Broadcast();
  const bool received = testnet::WaitUntil([&] {
    browser.Poll(0.05f, &rooms);
    return !rooms.empty();
  }, 1500);
  CHECK(received);
  CHECK(rooms.size() == 1);
  CHECK(rooms[0].name == "测试房间");
  CHECK(rooms[0].port == 19527);
  CHECK(rooms[0].players == 2);
  CHECK(rooms[0].max_players == 2);
  CHECK(!rooms[0].ip.empty());

  // TTL 过期后房间自动消失。
  browser.Poll(5.0f, &rooms);
  CHECK(rooms.empty());

  broadcaster.Stop();
  browser.Stop();
  return 0;
}
