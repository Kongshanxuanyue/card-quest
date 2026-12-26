#include "network/NetCommon.h"
#include "TestCheck.h"

#include <string>
#include <thread>

namespace {

void Push(net::LineBuffer& buffer, const std::string& text) {
  buffer.Push(text.data(), static_cast<int>(text.size()));
}

}  // namespace

int main() {
  using namespace net;

  // SplitString 保留空字段。
  const auto parts = SplitString("a|b||c", '|');
  CHECK(parts.size() == 4 && parts[0] == "a" && parts[1] == "b" &&
        parts[2].empty() && parts[3] == "c");
  const auto empty = SplitString("", '|');
  CHECK(empty.size() == 1 && empty[0].empty());

  // 单调时钟不倒退。
  const std::int64_t t1 = NowMillis();
  const std::int64_t t2 = NowMillis();
  CHECK(t2 >= t1);

  // 空队列。
  LineBuffer buffer;
  std::string line;
  CHECK(!buffer.Poll(&line));
  CHECK(!buffer.Peek(&line));
  CHECK(!buffer.TakeIf("MAP|", &line));

  // 一次写入多行；Peek 不消费。
  Push(buffer, "HELLO\nWORLD\n");
  CHECK(buffer.Peek(&line) && line == "HELLO");
  CHECK(buffer.Peek(&line) && line == "HELLO");
  CHECK(buffer.Poll(&line) && line == "HELLO");
  CHECK(buffer.Poll(&line) && line == "WORLD");
  CHECK(!buffer.Poll(&line));

  // 分片到达与空行丢弃。
  Push(buffer, "STA");
  CHECK(!buffer.Poll(&line));
  Push(buffer, "TE abc\nEND\n");
  CHECK(buffer.Poll(&line) && line == "STATE abc");
  CHECK(buffer.Poll(&line) && line == "END");
  Push(buffer, "\n\nA\n");
  CHECK(buffer.Poll(&line) && line == "A");
  CHECK(!buffer.Poll(&line));

  // Peek/TakeIf：前缀不匹配时保留队首，留给下一个场景。
  Push(buffer, "MAP|1\nREWARD|2\nSTATE x\n");
  CHECK(buffer.Peek(&line) && line == "MAP|1");
  CHECK(!buffer.TakeIf("STATE ", &line));
  CHECK(buffer.Peek(&line) && line == "MAP|1");
  CHECK(buffer.TakeIf("MAP|", &line) && line == "MAP|1");
  CHECK(buffer.TakeIf("REWARD|", &line) && line == "REWARD|2");
  CHECK(buffer.Peek(&line) && line == "STATE x");
  CHECK(buffer.TakeIf("STATE ", &line) && line == "STATE x");
  CHECK(!buffer.Poll(&line));

  // 过滤器就地消费 PING/PONG，其余消息保留。
  LineBuffer filtered;
  int ping_count = 0;
  int pong_count = 0;
  filtered.SetFilter([&](const std::string& value) {
    if (value == "PING") {
      ++ping_count;
      return true;
    }
    if (value == "PONG") {
      ++pong_count;
      return true;
    }
    return false;
  });
  Push(filtered, "PING\nCHAR 1\nPONG\n");
  CHECK(filtered.Poll(&line) && line == "CHAR 1");
  CHECK(!filtered.Poll(&line));
  CHECK(ping_count == 1 && pong_count == 1);

  // 超长且没有换行的数据整段丢弃，之后仍可正常收行。
  LineBuffer big;
  Push(big, std::string(70 * 1024, 'x'));
  Push(big, "OK\n");
  CHECK(big.Poll(&line) && line == "OK");

  // 空指针 line 参数允许忽略内容。
  LineBuffer sink;
  Push(sink, "X\n");
  CHECK(sink.Poll(nullptr));
  CHECK(!sink.Poll(nullptr));

  // 多线程同时 Push，主线程 Poll 能取到全部消息。
  LineBuffer shared;
  std::thread writer_a([&] {
    for (int i = 0; i < 200; ++i) Push(shared, "A" + std::to_string(i) + "\n");
  });
  std::thread writer_b([&] {
    for (int i = 0; i < 200; ++i) Push(shared, "B" + std::to_string(i) + "\n");
  });
  int received = 0;
  while (received < 400) {
    if (shared.Poll(&line)) {
      ++received;
    } else {
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
  }
  writer_a.join();
  writer_b.join();
  CHECK(!shared.Poll(&line));

  return 0;
}
