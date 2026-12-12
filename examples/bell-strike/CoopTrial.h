#pragma once

#include <array>
#include <string>
#include <vector>

#include "CardTrial.h"

namespace core {
class Run;
}

// 试玩界面只读取这些公开信息。抽牌顺序、随机数和可执行的战斗对象只留在房主端。
struct CoopFrame {
  struct Seat {
    std::string name, status;
    int hp = 0, max_hp = 0, block = 0, energy = 0;
    bool ended = false;
    std::vector<int> hand;
    int draw = 0, discard = 0;
  };
  std::array<Seat, 2> seats;
  std::string enemy, status, intent, message;
  int hp = 0, max_hp = 0;
  bool over = false, won = false;

  // 仅在整条 STATE 合法时更新画面，避免半条消息覆盖上一帧。
  bool Read(const std::string& snapshot);
};

// 单场协作演练复用已有的出牌和回合规则，手牌、护盾各自独立，铜钟的状态共享。
class CoopTrial {
 public:
  // 仅房主在大厅完成两人选角后调用。席位不足时返回 false，不改动当前演练。
  bool Start(const core::Run& run);
  // 传入手牌下标而非卡牌编号。越界、倒下或已结束回合的操作都不结算。
  bool Play(int seat, int slot);
  bool End(int seat);
  std::string Snapshot() const;

 private:
  bool CanAct(int seat) const;
  void ShareBell(int from);
  std::array<CardTrial, 2> players_;
  std::array<std::string, 2> names_;
  std::array<bool, 2> ended_{};
  std::string message_;
};
