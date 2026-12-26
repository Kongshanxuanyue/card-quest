#pragma once

// ============================================================================
// 主责：C（联机与平台）
// 说明：联机公共工具：Winsock 初始化、字符串拆分、单调时钟、线程安全按行队列。
//       接收线程只调用 LineBuffer::Push，主线程调用 Poll/Peek/TakeIf，
//       队列与半包缓冲统一由 mutex_ 保护。
// ============================================================================

#include <cstdint>
#include <functional>
#include <mutex>
#include <queue>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

using SOCKET = int;
#define INVALID_SOCKET (-1)
#define SOCKET_ERROR (-1)
inline int closesocket(SOCKET s) { return ::close(s); }
#endif

#ifdef _WIN32
#define CARDQUEST_SHUT_RDWR SD_BOTH
#else
#define CARDQUEST_SHUT_RDWR SHUT_RDWR
#endif

namespace net {

// accept / recvfrom 的长度参数在 Windows 是 int，在 POSIX 是 socklen_t
#ifdef _WIN32
using SocketLength = int;
#else
using SocketLength = socklen_t;
#endif

// 端口常量在 NetSession.h 的 kPort。

// 启动网络库（Windows 下是 WSAStartup；进程内只执行一次）。
// 失败返回 false，由调用方提示网络初始化失败，不抛异常。
bool NetInit();

// 按分隔符拆分，保留首尾和中间的空字段（协议解析依赖字段下标，不能省略空字段）。
std::vector<std::string> SplitString(const std::string& text, char delimiter);

// 单调时钟毫秒数：不受系统时间调整影响，用于心跳计时。
std::int64_t NowMillis();

// 行过滤器：返回 true 表示该行已由底层处理（如 PING/PONG），不再进入消息队列。
using LineFilter = std::function<bool(const std::string&)>;

// 线程安全的“按行”消息队列：接收线程推入字节流，主线程取出一条消息
class LineBuffer {
 public:
  void Push(const char* data, int size);
  bool Poll(std::string* line);
  // [C集成-01] C（刘建韬）：只查看队首，不弹出；用于场景间消息交接。
  bool Peek(std::string* line);
  // [C集成-01] C（刘建韬）：队首匹配前缀时才弹出，避免吞掉其他场景的消息。
  bool TakeIf(const std::string& prefix, std::string* line);
  // 在接收线程启动前设置；心跳等内部消息由此就地处理。
  void SetFilter(LineFilter filter);

 private:
  // mutex_ 同时保护 buffer_、inbox_ 与 filter_，保证接收线程 Push 与主线程取消息互斥。
  std::mutex mutex_;
  // inbox_ 存已切好的完整行；buffer_ 存尚未遇到换行符的半包。
  std::queue<std::string> inbox_;
  std::string buffer_;
  LineFilter filter_;
};

}  // namespace net
