#pragma once

#include <array>
#include <functional>
#include "CardTrial.h"
#include "cocos2d.h"

// 六个卡位共用同一套布局。战场负责结算，手牌栏只负责显示，并回传牌号和实体牌位置。
class HandView final : public cocos2d::Node {
 public:
  CREATE_FUNC(HandView);
  void Setup(std::function<void(int, int)> play);
  void Show(const CardTrial& trial, core::CharacterId role, bool build);
  void ClearHover();
  void PlayFeedback(int id, int hand_index);
  void onExit() override;

 private:
  struct Slot {
    cocos2d::MenuItem* face = nullptr;
    cocos2d::Label* note = nullptr;
    cocos2d::Vec2 rest;
    int id = -1, hand_index = -1;
  };
  void DrawFace(Slot& slot, int id);
  void Hover(int index);

  std::array<Slot, 6> slots_;
  std::function<void(int, int)> play_;
  const CardTrial* trial_ = nullptr;
  core::CharacterId role_ = core::CharacterId::kWarrior;
  bool build_ = false;
  int page_ = 0, pages_ = 1, hovered_ = -1;
  cocos2d::MenuItemLabel* next_ = nullptr;
};
