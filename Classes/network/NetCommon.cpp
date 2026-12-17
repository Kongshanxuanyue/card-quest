#include "NetCommon.h"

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

void LineBuffer::Push(const char* data, int size) {
  std::lock_guard<std::mutex> lock(mutex_);
  buffer_.append(data, static_cast<size_t>(size));
  size_t position = buffer_.find('\n');
  while (position != std::string::npos) {
    std::string line = buffer_.substr(0, position);
    buffer_.erase(0, position + 1);
    if (!line.empty()) inbox_.push(line);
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
