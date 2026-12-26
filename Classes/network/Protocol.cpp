#include "Protocol.h"

// [C集成-07] C（刘建韬）：新增 ROOM_STATE 房间席位状态同步消息。

#include <fstream>
#include <iterator>
#include <sstream>

#include "NetCommon.h"

// [C] C（刘建韬）：协议层实现。消息表是文档与校验的共同依据；
// 校验规则保持“宁可丢弃畸形消息，也不把异常数据交给业务层”的保守策略。

namespace net {
namespace {

// 严格解析十进制整数：拒绝空串、多余字符和超大数值，避免 atoi 把 "12abc" 当成 12。
bool ParseInt(const std::string& text, int* value) {
  if (text.empty() || text.size() > 9) return false;
  size_t index = 0;
  bool negative = false;
  if (text[0] == '-') {
    negative = true;
    index = 1;
    if (text.size() == 1) return false;
  }
  int result = 0;
  for (; index < text.size(); ++index) {
    const char ch = text[index];
    if (ch < '0' || ch > '9') return false;
    result = result * 10 + (ch - '0');
  }
  *value = negative ? -result : result;
  return true;
}

}  // namespace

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
      {"REWARD", "主机→客户端", "TCP 9527", "REWARD\\|<奖励数据>", "奖励",
       "主机广播奖励选项、牌组、血量与铜钱"},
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

// 写出协议文档：先读旧文件比对，内容一致返回 false，避免每次启动都写盘；
// 文件打不开或写入失败返回 false，由调用方决定是否提示，不抛异常。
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

// 校验一条 TCP 消息：限制总长度，按消息族检查参数范围/载荷非空/字段段数；
// 未知命令和畸形行一律返回 false，接收线程据此直接丢弃。
bool ValidateMessage(const std::string& line) {
  constexpr size_t kMaxMessageBytes = 64 * 1024;
  if (line.empty() || line.size() > kMaxMessageBytes) return false;

  // 无参数的固定消息
  if (line == "PING" || line == "PONG" || line == "READY" || line == "END" ||
      line == "START") {
    return true;
  }

  // 大厅：角色编号只有 0/1。
  if (line.rfind("CHAR ", 0) == 0) {
    int value = 0;
    return ParseInt(line.substr(5), &value) && value >= 0 && value <= 1;
  }

  // 地图：节点编号 0..99。
  if (line.rfind("VOTE ", 0) == 0) {
    int value = 0;
    return ParseInt(line.substr(5), &value) && value >= 0 && value <= 99;
  }

  // 战斗：手牌下标 0..99。
  if (line.rfind("PLAY ", 0) == 0) {
    int value = 0;
    return ParseInt(line.substr(5), &value) && value >= 0 && value <= 99;
  }

  // 奖励：-1 表示跳过，其余 0..99。
  if (line.rfind("REWARD ", 0) == 0) {
    int value = 0;
    return ParseInt(line.substr(7), &value) && value >= -1 && value <= 99;
  }

  // 带载荷的消息：载荷不能为空。
  if (line.rfind("REWARD|", 0) == 0) return line.size() > 7;
  if (line.rfind("MAP|", 0) == 0) return line.size() > 4;
  if (line.rfind("BATTLE|", 0) == 0) return line.size() > 7;
  if (line.rfind("STATE ", 0) == 0) return line.size() > 6;
  // [C集成-07] C（刘建韬）：联机房间结束后客户端同步自己的席位状态。
  if (line.rfind("ROOM_STATE|", 0) == 0) return line.size() > 11;

  // RESULT|胜负|种子：必须正好 3 段，胜负只能是 0/1，种子为非负整数。
  if (line.rfind("RESULT|", 0) == 0) {
    const std::vector<std::string> parts = SplitString(line, '|');
    if (parts.size() != 3) return false;
    if (parts[1] != "0" && parts[1] != "1") return false;
    int seed = 0;
    return ParseInt(parts[2], &seed) && seed >= 0;
  }

  // 未知命令一律丢弃，避免畸形或过期消息进入业务层。
  return false;
}

}  // namespace net
