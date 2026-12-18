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

 protected:
  virtual void Select(int index);
  void Render();
  void EnterBattle();

 private:
  const Run& DisplayRun() const;
  void BindInput();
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
  std::unique_ptr<Run> preview_;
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
