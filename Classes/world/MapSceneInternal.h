#pragma once

#include <functional>
#include <memory>

#include "cocos2d.h"
#include "Run.h"

namespace core {

class MapSceneBase : public cocos2d::Scene {
 public:
  CREATE_FUNC(MapSceneBase);
  void Setup(const std::function<void()>& enter_battle, bool client);
  // [C集成-07] C（刘建韬）：房间是 pushScene，返回地图时必须重新注册输入和 update。
  void onEnter() override;

 protected:
  virtual void Select(int index);
  void Render();
  void EnterBattle();
  // [C集成-07] C（刘建韬）：房间（商店/事件/休息）关闭后回调，联机主机在这里广播新地图。
  virtual void OnRoomClosed() {}
  // [C集成-07] C（刘建韬）：联机房间主机席位 0、客户端席位 1。返回是否成功打开。
  bool OpenRoom(int index, int seat);
  // [C集成-07] C（刘建韬）：主机进入战斗节点；客户端等待主机的 BATTLE 消息。
  void EnterBattleNode(int index);

 private:
  void BindInput();
  void ShowModes();
  void StartMode(Run::Layout layout);
  void ScrollTo(float offset);
  void Locate();
  int NodeAt(cocos2d::Vec2 point, int& floor) const;
  void Hover(cocos2d::Vec2 point);
  void HighlightKind(int index);
  void RefreshHighlights();
  int Hit(cocos2d::Vec2 point) const;
  void Activate(int index);

  cocos2d::Node* content_ = nullptr;
  cocos2d::Node* board_ = nullptr;
  cocos2d::Node* thumb_ = nullptr;
  std::function<void()> enter_battle_;
  bool client_ = false;
  bool leaving_ = false;
  int displayed_floor_ = -1;
  float offset_ = 0;
  float limit_ = 0;
  cocos2d::Vec2 start_;
  float start_offset_ = 0;
  cocos2d::DrawNode* matches_ = nullptr;
  cocos2d::DrawNode* focus_ = nullptr;
  cocos2d::Label* hint_ = nullptr;
  std::vector<cocos2d::Label*> legend_;
  int hover_floor_ = -1;
  int hover_index_ = -1;
  int selected_kind_ = -1;
  int pressed_ = -1;
  bool dragging_ = false;
};

// 奖励页已消费并应用下一层 MAP，进入时立即绘制，无需等待主机重复发送。
cocos2d::Scene* CreateSyncedClientMap(const std::function<void()>& enter_battle);

}  // namespace core
