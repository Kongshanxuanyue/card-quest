#pragma once

// ============================================================================
// 主责：C（联机与平台）
// 范围：跨模块方法签名和消息格式固定；NetHost/NetClient、线程和重连由 C 自由实现。
// 说明：C++ 不能把同一个类的成员拆到两个头文件，下面标记为 C 内部的方法
//       仍然留在这个文件里，但 A/B/D 不要调用。
// ============================================================================

#include <memory>
#include <string>

namespace net {

// 联机端口属于协议常量，客户端与主机共用
constexpr int kPort = 9527;

// 全局网络会话：同一进程只会有一种身份（主机或客户端）
class NetSession {
 public:
  static NetSession& Get();
  ~NetSession();

  // ---- C 内部：只有大厅用 ----

  bool StartHost(int port);
  bool Join(const std::string& ip, int port);
  bool PeerOnline() const;

  // ---- 跨模块：A/B/C/D 都会用 ----

  void Close();

  bool IsHost() const;
  bool Started() const;

  void Send(const std::string& line);
  // 会缓存，客户端断线重连后主机自动补发
  void SendState(const std::string& line);
  // 非阻塞：每帧在 update() 里循环取空，不能阻塞等待
  bool Poll(std::string* line);

  // [C集成-01] C（刘建韬）：按前缀查看/取消息，避免场景切换时适配层吞掉下一条消息。
  bool Peek(std::string* line);
  bool TakeIf(const std::string& prefix, std::string* line);

 private:
  NetSession();

  // 实现区：不属于契约，C 可自由调整（NetHost/NetClient 等）。
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace net
