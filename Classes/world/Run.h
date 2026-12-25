#pragma once

// ============================================================================
// 主责：B（冒险与地图）
// 范围：跨模块方法签名固定；B 内部方法、RunPlayer、楼层配置和私有实现可自由调整。
// 内部类型放在 RunInternal.h，其他模块不需要 include。
// 注意：TakeReward 内部自动推进楼层，外部不要重复推进。
// ============================================================================

#include <memory>
#include <string>
#include <vector>

#include "content/Types.h"

namespace core {

// B 内部类型，定义在 RunInternal.h
struct RunPlayer;
struct ShopStock;
struct EventOffer;
enum class EventAction;

// 共享结构：战斗后的遗物奖励（卡牌奖励走 RollReward）
struct LootDrop {
  std::string relic;
};

// B 模块预览用分类。共享枚举由 A 维护，协议按名称编码，V1 不发送扩展类型。
namespace room {
constexpr NodeType kElite = static_cast<NodeType>(2);
constexpr NodeType kShop = static_cast<NodeType>(3);
constexpr NodeType kEvent = static_cast<NodeType>(4);
constexpr NodeType kRest = static_cast<NodeType>(5);
}  // namespace room

// 保留前两项的顺序，兼容基础版 {type, enemy_id} 初始化。
struct MapNode {
  NodeType type = NodeType::kBattle;
  std::string enemy_id;  // 仅战斗使用，V2 公开地图不传此字段。
  int node_id = -1;     // 本局唯一。-1 表示基础版未分配。
  int column = -1;      // 从左到右，起点为 0。
  std::vector<int> next_ids{};  // 下一层的节点 ID，不是数组下标。
};

// 一局冒险：种子、地图、玩家、奖励、路线投票
class Run {
 public:
  static Run& Get();
  ~Run();

  // ---- 跨模块：其他模块会调用，签名固定 ----

  void NewGame(CharacterId id, unsigned seed = 0);
  void NewCoopGame(CharacterId host, unsigned seed = 0);
  void SetCharacter(int player_index, CharacterId id);
  void Reset();

  unsigned seed() const;
  unsigned last_seed() const;

  int floor() const;
  bool boss_floor() const;

  const MapNode& CurrentEnemy() const;

  void SetHp(int player_index, int hp);

  // 把当前玩家状态转成 Battle::Setup 需要的格式
  std::vector<PlayerSetup> MakeSetups() const;

  // 每个玩家各自摇三张牌
  std::vector<std::vector<int>> RollReward();
  // 幂等：已经摇过就返回原结果，用于重发奖励界面
  std::vector<std::vector<int>> EnsureReward();
  // 传 -1 表示跳过；内部会推进楼层
  void TakeReward(int host_index, int client_index);

  // 首次生成战利品时发放铜钱及可选遗物。每个席位保留一项，无遗物时 ID 为空。
  std::vector<LootDrop> RollLoot();
  const std::vector<LootDrop>& last_loot() const;

  // A 生成奖励消息用，格式见 docs/接口契约.md 4.6
  std::string SerializeReward() const;

  // 客户端先接收 MAP 建立席位，再应用完整 REWARD 行。失败不修改本局。
  // 重发不会重复获得遗物，选牌后等待主机下发下一张地图。
  bool ApplyReward(const std::string& line);

  // ---- B 内部：只有地图场景用，可自由调整 ----

  // 默认按种子生成，固定模板供已知路线的回归测试使用。
  enum class Layout { kSeeded, kFixed, kQuick };
  bool quick_mode() const;
  // [C集成-07] C（刘建韬）：联机双人局：房间节点由主机处理，MAP 会同步给客户端。
  bool cooperative() const;
  int source_level() const;  // 当前节点采用的原版楼层规则，从 1 起算。
  void StartTowerRun(CharacterId id, unsigned seed, Layout layout = Layout::kSeeded);
  unsigned tower_version() const;
  bool tower_fallback() const;
  // 离线预览。传入已走过的节点 ID，停在待选层；失败不替换当前局。
  bool StartMapPreview(CharacterId id, const std::vector<std::vector<MapNode>>& layout,
                       const std::vector<int>& visited_ids = {});
  // 界面预览使用独立实例，不写入当前冒险或发送联机消息。
  std::unique_ptr<Run> CreateTowerPreview(Layout layout = Layout::kSeeded) const;
  bool AdvancePreview(int index);
  int floor_count() const;
  const std::vector<std::vector<MapNode>>& map() const;
  const std::vector<RunPlayer>& players() const;

  // [C集成-07] C（刘建韬）：房间操作按席位结算，seat 默认 0 表示主机。
  void ChooseNode(int index, int seat = 0);
  // 打开房间时保存编号，回调须传回原编号，防止旧页面误结算新节点。
  using RoomTicket = unsigned long long;
  RoomTicket room_ticket() const;
  const ShopStock* shop(RoomTicket ticket, int seat = 0) const;
  bool BuyShopItem(RoomTicket ticket, int index, int seat = 0);
  bool RemoveShopCard(RoomTicket ticket, int index, int seat = 0);
  bool LeaveShop(RoomTicket ticket);
  const EventOffer* event_offer(RoomTicket ticket, int seat = 0) const;
  bool ResolveEvent(RoomTicket ticket, EventAction action, int target = -1, int seat = 0);
  bool CompleteEvent(RoomTicket ticket, int seat = 0);  // 免费离开
  bool ConfirmRest(RoomTicket ticket, int seat = 0);
  // [C集成-07] C（刘建韬）：联机房间结束后，客户端把自己的席位状态同步给主机。
  std::string SerializePlayerState(int seat) const;
  bool ApplyPlayerState(const std::string& line);
  bool chapter_finished() const;
  // 仅在创建战斗场景失败时撤销锁定，允许重新选路。
  void CancelFailedBattleStart();
  int chosen_node() const;
  int arrived_node() const;
  int visited_node(int floor_index) const;
  bool CanEnterNode(int index) const;
  NodeType current_node_type() const;

  void SetVote(int index);
  int vote_node() const;

  // 生成地图消息，格式见 docs/接口契约.md 4.5
  std::string SerializeMap() const;

  // 客户端接收完整 MAP 行，无需先开局。格式或数据非法时返回 false，原状态不变。
  bool ApplyMap(const std::string& line);

 private:
  Run();

  // 实现区：不属于契约，B 可自由调整。
  bool CompleteRoom(NodeType expected, RoomTicket ticket);
  // 跨重开保持递增，即使种子和路径相同也不会复用旧页面的编号。
  RoomTicket sequence_ = 0;
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace core
