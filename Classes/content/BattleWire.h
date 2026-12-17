#pragma once

#include <string>
#include <vector>

namespace core {
namespace wire {

// 共享给地图、奖励与战斗快照解析，保留空字段。
std::vector<std::string> Split(const std::string& text, char delimiter);
bool Number(const std::string& text, int& value);
bool Cards(const std::string& text, std::vector<int>& cards);

}  // namespace wire
}  // namespace core
