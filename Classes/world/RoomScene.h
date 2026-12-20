#pragma once

#include "RunInternal.h"
#include "content/Content.h"
#include "framework/GamePalette.h"
#include "framework/SceneUtil.h"
#include "framework/SceneUtilInternal.h"

namespace core {

class RoomScene : public cocos2d::Scene {
 public:
  // [C集成-07] C（刘建韬）：新增 seat 参数，房间内按席位读取玩家数据。
  void Setup(Run& run, bool trial, int seat, const std::function<void()>& back) {
    run_ = &run;
    ticket_ = run.room_ticket();
    trial_ = trial;
    seat_ = seat;
    back_ = back;
    auto director = cocos2d::Director::getInstance();
    const auto size = director->getVisibleSize();
    auto root = cocos2d::Node::create();
    root->setContentSize({960, 640});
    root->setAnchorPoint({.5f, .5f});
    root->setScale(std::min(size.width / 960, size.height / 640));
    root->setPosition(director->getVisibleOrigin() + cocos2d::Vec2(size.width / 2, size.height / 2));
    addChild(root);
    uiutil::PageGround(root);
    page_ = cocos2d::Node::create();
    root->addChild(page_);
    ShowRoom();
  }

 protected:
  virtual void ShowRoom() = 0;
  void ReturnToMap() {
    back_();
    cocos2d::Director::getInstance()->popScene();
  }

  Run* run_ = nullptr;
  Run::RoomTicket ticket_ = 0;
  bool trial_ = false;
  // [C集成-07] C（刘建韬）：房间当前席位，商店/事件/休息都按它取玩家。
  int seat_ = 0;
  cocos2d::Node* page_ = nullptr;
  std::function<void()> back_;

  static std::string Effects(const CardDef& c) {
    std::string s;
    if (c.damage) s += "伤害 " + std::to_string(c.damage);
    if (c.hits > 1) s += "×" + std::to_string(c.hits);
    if (c.block) s += " 护盾 " + std::to_string(c.block);
    if (c.draw) s += " 抽牌 " + std::to_string(c.draw);
    if (c.poison) s += " 中毒 " + std::to_string(c.poison);
    if (c.consume_poison) s += " 引爆中毒";
    return s;
  }

  void Button(const std::string& label, float x, float y, float width, bool enabled,
              const std::function<void()>& action) {
    auto b = uiutil::MakePanelButton(page_, label, {x, y}, width,
        enabled ? palette::kPrimary : palette::kSecondary, action);
    b->setEnabled(enabled);
  }
};
}  // namespace core
