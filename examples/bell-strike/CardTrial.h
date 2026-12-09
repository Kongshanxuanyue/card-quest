#pragma once

#include <random>
#include <array>
#include <string>
#include <vector>
#include "content/Content.h"

// 演练和正式战斗可以读取同一份角色、牌组和遗物配置。
core::PlayerSetup RelicDemoPlayer();

// 本地试玩用这套状态演练出牌。正式战斗和联机回合由 Battle 管理。
struct CardTrial {
  void Reset(core::CharacterId role);
  void BeginEncounter(const core::PlayerSetup& player, bool final_bell, unsigned seed);
  static std::array<int, 3> EncounterPattern(bool final_bell);
  // 回合编号从 1 开始，数组下标从 0 开始。用余数循环读取铜钟本回合和下一回合的攻击值，0 表示蓄势。
  int Incoming() const { return strikes_[(turn - 1) % strikes_.size()]; }
  int NextIncoming() const { return strikes_[turn % strikes_.size()]; }
  int ProjectedLoss() const;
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
  std::array<int, 3> strikes_{{6, 6, 6}};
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
