#pragma once

#include <string>
#include <vector>

namespace net {

// 协议消息表条目。所有联机消息都登记在这里，Markdown 文档由它生成。
struct ProtocolMessage {
  std::string name;
  std::string direction;
  std::string transport;
  std::string format;
  std::string stage;
  std::string description;
};

// 单一消息来源：新增或修改消息时只改这里。
const std::vector<ProtocolMessage>& ProtocolMessages();

// 根据消息表生成 Markdown 文本。
std::string BuildProtocolMarkdown();

// 把 Markdown 写到 path；内容未变化时返回 false（不重复写盘）。
bool WriteProtocolMarkdown(const std::string& path);

// 校验一条 TCP 消息的格式（字段数、数值范围、长度）。
// 返回 false 表示畸形，应直接丢弃，不要交给业务层。
bool ValidateMessage(const std::string& line);

}  // namespace net
