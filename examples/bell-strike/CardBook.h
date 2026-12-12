#pragma once

#include <functional>
#include <vector>

#include "cocos2d.h"
#include "content/Types.h"

struct TrialSession;

class CardBook final : public cocos2d::Layer {
 public:
  CREATE_FUNC(CardBook);
  void Setup(TrialSession& session, std::function<void()> close,
             std::function<void(core::CharacterId, int)> play);
  void Open();

 private:
  // 一行连起左侧牌名、手中份数和中央卡面。首次选中这行才创建大卡面。
  struct Row {
    core::CharacterId role;
    int id;
    int page;
    float y;
    cocos2d::MenuItemLabel* select;
    cocos2d::Label* count;
    cocos2d::MenuItemLabel* face = nullptr;
  };
  void Browse(core::CharacterId role, int page = 0);
  void Refresh();
  TrialSession* session_ = nullptr;
  std::function<void(core::CharacterId, int)> play_;
  core::CharacterId browsing_ = core::CharacterId::kWarrior;
  int selected_ = -1;
  int page_ = 0;
  std::vector<Row> rows_;
  cocos2d::MenuItemLabel *warden_, *herbalist_, *next_;
  cocos2d::Node *highlight_, *role_mark_;
  cocos2d::Label *instruction_, *status_;
};
