#pragma once

// ============================================================================
// 主责：A（战斗与卡牌）
// 范围：A 模块内部接口，其他模块不直接调用；A 可以自由调整本文件。跨模块只依赖 Types.h 的 PlayerSetup 和 docs/接口契约.md 4.4 的 STATE 格式。
// 使用顺序：Setup -> Start -> PlayCard/EndTurn -> over/win -> Serialize
// ============================================================================

#include <memory>
#include <string>
#include <vector>

#include "Types.h"

namespace core {

// 战斗单位由 A 在自己的实现头文件中定义；其他模块只通过指针使用。
class Player;
class Enemy;

// 一场战斗：1 个玩家（单机）或 2 个玩家（联机）
// 联机约定：主机 player_index = 0，客户端 player_index = 1
class Battle {
 public:
  Battle();
  ~Battle();

  // 必须最先调用；players 数量为 1 或 2。
  // seed 用于洗牌。敌人依行动表和出牌反应决定意图，联机由主机结算。
  void Setup(const std::vector<PlayerSetup>& players, const std::string& enemy_id, unsigned seed);

  // 必须在 Setup 之后调用一次：抽初始手牌、触发战斗开始遗物、生成首个意图。
  void Start();

  int player_count() const;
  Player* GetPlayer(int index);
  Enemy* GetEnemy();

  // 失败返回 false，并把原因写入 error；失败时战斗状态不改变。
  bool PlayCard(int player_index, int hand_index, std::string* error);
  bool EndTurn(int player_index, std::string* error);

  bool over() const;
  bool win() const;
  int turn() const;
  const std::vector<std::string>& log() const;

  // 联机快照，格式见 docs/接口契约.md 的 4.4 节。
  std::string Serialize() const;
  // 传入不含 STATE 前缀的快照。失败保留原状态，成功后只供客户端显示。
  bool ApplySnapshot(const std::string& snapshot);

 private:
  // 实现区：不属于契约，A 可自由调整。
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace core
