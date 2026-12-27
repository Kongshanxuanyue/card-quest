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
// [C集成-09] C（刘建韬）：9527 被占用时的备用端口，实际端口会写入发现广播。
constexpr int kAltPort = 9528;

// 全局网络会话：同一进程只会有一种身份（主机或客户端）
class NetSession {
 public:
  static NetSession& Get();
  ~NetSession();

  // ---- C 内部：只有大厅用 ----

  // 启动主机监听；失败返回 false，可用 LastStartPortInUse() 区分端口占用与其他错误。
  bool StartHost(int port);
  // 启动客户端后台连接；返回 true 只表示已开始尝试，结果由 State() 轮询。
  bool Join(const std::string& ip, int port);
  bool PeerOnline() const;
  // 上次 StartHost 是否因端口被占用而失败，供大厅给出具体提示。
  bool LastStartPortInUse() const;

  // ---- 跨模块：A/B/C/D 都会用 ----

  // 关闭当前连接并清空会话状态；可重复调用，只有确实在运行时才记诊断日志。
  void Close();

  bool IsHost() const;
  bool Started() const;

  // 连接状态，供重连提示 UI 使用。
  // kWaiting：主机等待对手；kConnecting：客户端正在重连；
  // kPeerOffline：主机侧对手掉线；kHostGone：客户端重连超时，主机已离开。
  enum class LinkState {
    kStopped,
    kWaiting,
    kConnecting,
    kConnected,
    kPeerOffline,
    kHostGone,
  };
  LinkState State() const;
  // 客户端断线后已尝试重连的次数；主机侧固定为 0。
  int ReconnectAttempts() const;
  // 最近一次心跳往返延迟（毫秒），0 表示还没测到或未连接。
  int LatencyMs() const;

  void Send(const std::string& line);
  // 会缓存，客户端断线重连后主机自动补发
  void SendState(const std::string& line);
  // 非阻塞：每帧在 update() 里循环取空，不能阻塞等待
  bool Poll(std::string* line);

  // [C集成-01] C（刘建韬）：按前缀查看/取消息，避免场景切换时适配层吞掉下一条消息。
  bool Peek(std::string* line);
  bool TakeIf(const std::string& prefix, std::string* line);

  // [C集成-09] C（刘建韬）：最近关键事件日志，供大厅“导出诊断”使用。
  void LogEvent(const std::string& text);
  std::string RecentLog() const;

 private:
  NetSession();

  // 实现区：不属于契约，C 可自由调整（NetHost/NetClient 等）。
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace net
