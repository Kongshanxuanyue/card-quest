#include "NetCommon.h"

#include <chrono>
#include <utility>

// [C] C（刘建韬）：联机公共工具实现。Push 由接收线程调用，Poll/Peek/TakeIf 由主线程调用。

namespace net {

bool NetInit() {
#ifdef _WIN32
  static bool started = false;
  if (!started) {
    WSADATA data;
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0) return false;
    started = true;
  }
#endif
  return true;
}

std::vector<std::string> SplitString(const std::string& text, char delimiter) {
  std::vector<std::string> parts;
  std::string current;
  for (char ch : text) {
    if (ch == delimiter) {
      parts.push_back(current);
      current.clear();
    } else {
      current.push_back(ch);
    }
  }
  parts.push_back(current);
  return parts;
}

// 用 steady_clock 而不是系统时间：用户调整系统时间不会影响心跳超时判断。
std::int64_t NowMillis() {
  using namespace std::chrono;
  return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

void LineBuffer::SetFilter(LineFilter filter) {
  std::lock_guard<std::mutex> lock(mutex_);
  filter_ = std::move(filter);
}

void LineBuffer::Push(const char* data, int size) {
  // 加锁覆盖整段处理：半包拼接、切行、过滤和入队必须原子完成，主线程才能安全取行。
  std::lock_guard<std::mutex> lock(mutex_);
  buffer_.append(data, static_cast<size_t>(size));

  // 超长且没有换行：视为畸形数据直接丢弃，避免缓冲区被无限撑大。
  constexpr size_t kMaxPendingBytes = 64 * 1024;
  if (buffer_.size() > kMaxPendingBytes && buffer_.find('\n') == std::string::npos) {
    buffer_.clear();
    return;
  }

  size_t position = buffer_.find('\n');
  while (position != std::string::npos) {
    std::string line = buffer_.substr(0, position);
    buffer_.erase(0, position + 1);
    // 空行直接丢弃，不进入业务队列，避免场景把空消息当成有效指令。
    if (!line.empty()) {
      // 心跳等内部消息就地消费，避免进入业务队列后挡住正常消息。
      if (!filter_ || !filter_(line)) inbox_.push(line);
    }
    position = buffer_.find('\n');
  }
}

bool LineBuffer::Poll(std::string* line) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (inbox_.empty()) return false;
  if (line != nullptr) *line = inbox_.front();
  inbox_.pop();
  return true;
}

// [C集成-01] C（刘建韬）：场景切换时先看队首，避免适配层抢走下一条消息。
bool LineBuffer::Peek(std::string* line) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (inbox_.empty()) return false;
  if (line != nullptr) *line = inbox_.front();
  return true;
}

// [C集成-01] C（刘建韬）：只消费自己前缀的消息，其他消息留在队列里。
bool LineBuffer::TakeIf(const std::string& prefix, std::string* line) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (inbox_.empty() || inbox_.front().rfind(prefix, 0) != 0) return false;
  if (line != nullptr) *line = inbox_.front();
  inbox_.pop();
  return true;
}

}  // namespace net
