#include "network/Protocol.h"
#include "TestCheck.h"

#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

int main() {
  using namespace net;

  // 消息表是协议文档的唯一来源。
  const auto& messages = ProtocolMessages();
  CHECK(!messages.empty());
  CHECK(messages.size() >= 14);
  bool has_result = false;
  bool has_discovery = false;
  for (const auto& message : messages) {
    CHECK(!message.name.empty() && !message.direction.empty() &&
          !message.transport.empty() && !message.format.empty() &&
          !message.stage.empty() && !message.description.empty());
    if (message.name == "RESULT") has_result = true;
    if (message.name == "CARDQUEST_ROOM") has_discovery = true;
  }
  CHECK(has_result && has_discovery);

  const std::string markdown = BuildProtocolMarkdown();
  CHECK(markdown.find("# CardQuest 联机协议") != std::string::npos);
  CHECK(markdown.find("TCP `9527`") != std::string::npos);
  CHECK(markdown.find("UDP `9529`") != std::string::npos);
  for (const auto& message : messages) {
    CHECK(markdown.find("| " + message.name + " |") != std::string::npos);
    CHECK(markdown.find(message.format) != std::string::npos);
  }

  // 写入文档：首次写入返回 true，内容不变时返回 false。
  const std::string path = "protocol_test_output.md";
  std::remove(path.c_str());
  CHECK(WriteProtocolMarkdown(path));
  {
    std::ifstream input(path, std::ios::binary);
    const std::string content((std::istreambuf_iterator<char>(input)),
                              std::istreambuf_iterator<char>());
    CHECK(content == markdown);
  }
  CHECK(!WriteProtocolMarkdown(path));
  std::remove(path.c_str());

  // ValidateMessage：固定无参数消息。
  CHECK(ValidateMessage("PING"));
  CHECK(ValidateMessage("PONG"));
  CHECK(ValidateMessage("READY"));
  CHECK(ValidateMessage("END"));
  CHECK(ValidateMessage("START"));
  CHECK(!ValidateMessage(""));
  CHECK(!ValidateMessage("PING "));
  CHECK(!ValidateMessage("ping"));
  CHECK(!ValidateMessage("UNKNOWN"));

  // 大厅 CHAR 只允许 0/1。
  CHECK(ValidateMessage("CHAR 0"));
  CHECK(ValidateMessage("CHAR 1"));
  CHECK(!ValidateMessage("CHAR 2"));
  CHECK(!ValidateMessage("CHAR -1"));
  CHECK(!ValidateMessage("CHAR "));
  CHECK(!ValidateMessage("CHAR 1 "));
  CHECK(!ValidateMessage("CHAR abc"));

  // 地图 VOTE 0..99。
  CHECK(ValidateMessage("VOTE 0"));
  CHECK(ValidateMessage("VOTE 99"));
  CHECK(!ValidateMessage("VOTE 100"));
  CHECK(!ValidateMessage("VOTE -1"));
  CHECK(!ValidateMessage("VOTE "));

  // 战斗 PLAY 0..99。
  CHECK(ValidateMessage("PLAY 0"));
  CHECK(ValidateMessage("PLAY 99"));
  CHECK(!ValidateMessage("PLAY 100"));
  CHECK(!ValidateMessage("PLAY -1"));

  // 奖励选择 REWARD -1..99；广播 REWARD| 载荷不能为空。
  CHECK(ValidateMessage("REWARD -1"));
  CHECK(ValidateMessage("REWARD 0"));
  CHECK(ValidateMessage("REWARD 99"));
  CHECK(!ValidateMessage("REWARD -2"));
  CHECK(!ValidateMessage("REWARD 100"));
  CHECK(ValidateMessage("REWARD|1,2,3"));
  CHECK(!ValidateMessage("REWARD|"));

  // 带载荷消息。
  CHECK(ValidateMessage("MAP|1|2"));
  CHECK(!ValidateMessage("MAP|"));
  CHECK(ValidateMessage("BATTLE|0"));
  CHECK(!ValidateMessage("BATTLE|"));
  CHECK(ValidateMessage("STATE x"));
  CHECK(!ValidateMessage("STATE "));
  CHECK(ValidateMessage("ROOM_STATE|1|20|50|50||"));
  CHECK(!ValidateMessage("ROOM_STATE|"));

  // RESULT 必须 3 段、胜负 0/1、种子非负整数。
  CHECK(ValidateMessage("RESULT|1|123456"));
  CHECK(ValidateMessage("RESULT|0|0"));
  CHECK(!ValidateMessage("RESULT|2|1"));
  CHECK(!ValidateMessage("RESULT|1|"));
  CHECK(!ValidateMessage("RESULT|1|-1"));
  CHECK(!ValidateMessage("RESULT|1|abc"));
  CHECK(!ValidateMessage("RESULT|1|123|4"));
  CHECK(!ValidateMessage("RESULT|"));

  // 超长消息拒绝。
  CHECK(!ValidateMessage(std::string(64 * 1024 + 1, 'A')));

  return 0;
}
