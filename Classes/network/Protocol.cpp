#include "Protocol.h"

#include <fstream>
#include <iterator>
#include <sstream>

namespace net {

const std::vector<ProtocolMessage>& ProtocolMessages() {
  static const std::vector<ProtocolMessage> kMessages = {
      {"PING", "双向", "TCP 9527", "PING", "通用", "心跳请求，每 2 秒发送一次"},
      {"PONG", "双向", "TCP 9527", "PONG", "通用", "心跳应答，收到 PING 立即回复"},
      {"READY", "客户端→主机", "TCP 9527", "READY", "大厅", "客户端准备完毕"},
      {"CHAR", "客户端→主机", "TCP 9527", "CHAR <角色编号>", "大厅", "客户端选择角色"},
      {"START", "主机→客户端", "TCP 9527", "START", "大厅", "主机开始章节，客户端进入地图"},
      {"VOTE", "客户端→主机", "TCP 9527", "VOTE <节点编号>", "地图", "客户端选择地图节点"},
      {"MAP", "主机→客户端", "TCP 9527", "MAP\\|<地图数据>", "地图", "主机广播地图状态"},
      {"BATTLE", "主机→客户端", "TCP 9527", "BATTLE\\|<标志>", "地图", "主机通知客户端进入战斗"},
      {"PLAY", "客户端→主机", "TCP 9527", "PLAY <手牌下标>", "战斗", "客户端打出一张牌"},
      {"END", "客户端→主机", "TCP 9527", "END", "战斗", "客户端结束回合"},
      {"STATE", "主机→客户端", "TCP 9527", "STATE <快照>", "战斗", "主机广播战斗快照"},
      {"RESULT", "主机→客户端", "TCP 9527", "RESULT\\|<1/0>\\|<种子>", "地图/战斗/奖励",
       "主机广播战斗结果"},
      {"REWARD", "客户端→主机", "TCP 9527", "REWARD <奖励下标>", "奖励",
       "客户端选择奖励，-1 表示跳过"},
      {"REWARD", "主机→客户端", "TCP 9527", "REWARD\\|<奖励数据>", "奖励", "主机广播奖励选项"},
      {"CARDQUEST_ROOM", "主机→局域网", "UDP 9529",
       "CARDQUEST_ROOM\\|<房间名>\\|<TCP端口>\\|<人数>\\|<上限>", "发现", "主机每秒广播房间信息"},
  };
  return kMessages;
}

std::string BuildProtocolMarkdown() {
  std::ostringstream out;
  out << "# CardQuest 联机协议\n\n";
  out << "> 本文件由 `Classes/network/Protocol.cpp` 的消息表自动生成，请勿手改。\n\n";
  out << "## 传输与心跳\n\n";
  out << "- TCP `9527`：对战消息，按 `\\n` 分行。\n";
  out << "- UDP `9529`：局域网房间发现广播。\n";
  out << "- 双方每 2 秒发送 `PING`，收到后立即回 `PONG`；6 秒内没有任何数据即判定掉线并触发重连。\n\n";
  out << "## 消息表\n\n";
  out << "| 消息 | 方向 | 传输 | 格式 | 阶段 | 说明 |\n";
  out << "| --- | --- | --- | --- | --- | --- |\n";
  for (const ProtocolMessage& message : ProtocolMessages()) {
    out << "| " << message.name << " | " << message.direction << " | " << message.transport
        << " | " << message.format << " | " << message.stage << " | " << message.description
        << " |\n";
  }
  out << "\n";
  return out.str();
}

bool WriteProtocolMarkdown(const std::string& path) {
  const std::string content = BuildProtocolMarkdown();
  std::ifstream input(path, std::ios::binary);
  if (input) {
    const std::string existing((std::istreambuf_iterator<char>(input)),
                               std::istreambuf_iterator<char>());
    input.close();
    if (existing == content) return false;  // 内容没变，不重复写盘
  }
  std::ofstream output(path, std::ios::binary | std::ios::trunc);
  if (!output) return false;
  output << content;
  return output.good();
}

}  // namespace net
