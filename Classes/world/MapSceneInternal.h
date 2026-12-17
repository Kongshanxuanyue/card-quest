#pragma once

#include <functional>

#include "cocos2d.h"

namespace core {

// 单机与联机共用绘制和选路校验。单机工程无需链接网络模块。
class MapSceneBase : public cocos2d::Scene {
 public:
  CREATE_FUNC(MapSceneBase);
  void Setup(const std::function<void()>& enter_battle, bool client);

 protected:
  virtual void Select(int index);
  void Render();
  void EnterBattle();

 private:
  cocos2d::Node* content_ = nullptr;
  cocos2d::Menu* menu_ = nullptr;
  std::function<void()> enter_battle_;
  bool client_ = false;
  bool leaving_ = false;
};

}  // namespace core
