#pragma once

#include <random>
#include <array>
#include <string>
#include <vector>
#include "content/Content.h"

// 演练和正式战斗可以读取同一份角色、牌组和遗物配置。
core::PlayerSetup RelicDemoPlayer();
const core::EnemyDef& TrialBell(bool final_bell);

// 预览只计算数值，真正出牌时才扣费、移牌和触发遗物。
struct CardAmounts {
  int damage = 0, block_gained = 0, block_spent = 0, poison_spent = 0;
  int energy_gained = 0, draw = 0;
};

// 本地试玩用这套状态演练出牌。正式战斗和联机回合由 Battle 管理。
struct CardTrial {
  void Reset(core::CharacterId role);
  void BeginEncounter(const core::PlayerSetup& player, bool final_bell, unsigned seed);
  int Incoming() const { return AttackAt(turn - 1); }
  int NextIncoming() const { return AttackAt(turn); }
  int ProjectedLoss() const;
  CardAmounts Preview(const core::CardDef& card) const;
  bool Play(int id, int slot = -1);
  void EndTurn();
  bool Finished() const { return player_hp == 0 || target_hp == 0; }
  std::string Unavailable(int id) const;

  static constexpr int kPlayerHp = 24;
  static constexpr int kTargetHp = 36;
  int turn = 1, energy = 3;
  int player_hp = kPlayerHp, target_hp = kTargetHp;
  int player_max = kPlayerHp, target_max = kTargetHp;
  int block = 0, strength = 0, poison = 0, vulnerable = 0;
  bool retain = false;
  // 三个容器只管当前这场战斗。每个元素代表一张实体牌，相同牌号可以出现多次。
  std::vector<int> hand, draw_pile, discard;
  std::vector<std::string> relics, history;
  std::string message;

 private:
  int Draw(int count);
  void TriggerRelics(core::RelicTrigger timing, const core::CardDef* played = nullptr);
  void Record(const std::string& event);
  int AttackAt(int index) const;
  const core::EnemyDef* bell_ = nullptr;
  std::mt19937 rng_;
};

// 牌册和练习场共享同一场演练，切换页面会保留两名角色各自的进度。
struct TrialSession {
  TrialSession();
  CardTrial& For(core::CharacterId role);
  core::CharacterId active = core::CharacterId::kWarrior;

 private:
  std::array<CardTrial, 2> trials_;
};
