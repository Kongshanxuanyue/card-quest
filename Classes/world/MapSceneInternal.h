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

// 奖励页已消费并应用下一层 MAP，进入时立即绘制，无需等待主机重复发送。
cocos2d::Scene* CreateSyncedClientMap(const std::function<void()>& enter_battle);

}  // namespace core
