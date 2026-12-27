#pragma once

// ============================================================================
// 主责：C（联机与平台）
// 说明：地图阶段联机适配层。主机广播 MAP 并接收双方 VOTE，
//       客户端发送 VOTE 并接收 VOTE/MAP/BATTLE/RESULT；每帧由地图场景调用 Poll()。
// ============================================================================

#include <functional>
#include <string>
#include <utility>

namespace net {

// MapScene 的联机适配层：主机广播 MAP，客户端发送 VOTE 并接收 MAP / RESULT。
class MapNet {
 public:
  enum class Mode { kSingle, kHost, kClient };

  using VoteHandler = std::function<void(int node_index)>;
  using MapHandler = std::function<void(const std::string& line)>;
  using BattleHandler = std::function<void()>;
  using ResultHandler = std::function<void(bool win, unsigned seed)>;

  void SetMode(Mode mode) { mode_ = mode; }
  Mode mode() const { return mode_; }
  bool networked() const { return mode_ != Mode::kSingle; }

  void SetVoteHandler(VoteHandler handler) { on_vote_ = std::move(handler); }
  void SetMapHandler(MapHandler handler) { on_map_ = std::move(handler); }
  void SetBattleHandler(BattleHandler handler) { on_battle_ = std::move(handler); }
  void SetResultHandler(ResultHandler handler) { on_result_ = std::move(handler); }

  // 客户端：把自己的选点发给主机。
  bool SendVote(int node_index);
  // 主机：广播 Run::SerializeMap() 生成的整行 MAP|...
  bool BroadcastMap(const std::string& serialized_map);

  // 每帧调用，非阻塞地取完当前消息。
  void Poll();
  void Reset();

 private:
  Mode mode_ = Mode::kSingle;
  VoteHandler on_vote_;
  MapHandler on_map_;
  BattleHandler on_battle_;
  ResultHandler on_result_;
};

}  // namespace net
