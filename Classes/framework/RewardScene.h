#pragma once

#include <functional>
#include <string>
#include <vector>

namespace cocos2d {
class Scene;
}

namespace uiutil {
// deck 保存本局所有牌的编号，重复牌也逐张计入。context 说明玩家是在首战、挑奖励，还是已经进入第二战。
cocos2d::Scene* CreateDeckScene(const std::vector<int>& deck, const std::string& context = {});

// 调用方提供候选牌并推进流程。选牌时，回调收到从 0 开始的下标；跳过时收到 -1。
cocos2d::Scene* CreateRewardScene(const std::vector<int>& deck, const std::vector<int>& offers,
                                  const std::string& relic_id,
                                  const std::function<void(int)>& choose);
// 结算页展示调用方传入的胜负和本局统计。玩家点返回时才执行 leave，方便先看完结果。
cocos2d::Scene* CreateResultScene(bool won, const std::string& outcome, const std::string& details,
                                  const std::string& choice, const std::function<void()>& leave);
}  // uiutil 命名空间
