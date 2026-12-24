#pragma once

#include <functional>
#include <string>
#include <vector>

namespace cocos2d {
class Scene;
}

namespace uiutil {
// 同名牌按份数合并展示，查看牌组不会改变出牌和选牌状态。
cocos2d::Scene* CreateDeckScene(const std::vector<int>& deck, const std::string& context = {});
// 进入大厅或另一场战斗时清除本次奖励确认，避免下一层沿用相同的选择。
void ClearRewardChoice();

// 调用方提供候选牌并推进流程。选牌时，回调收到从 0 开始的下标；跳过时收到 -1。
cocos2d::Scene* CreateRewardScene(const std::vector<int>& deck, const std::vector<int>& offers,
                                  const std::string& relic_id,
                                  const std::function<void(int)>& choose,
                                  const std::string& encounter_hint = {});
// 结算页展示调用方传入的胜负和本局统计。玩家点返回时才执行 leave，方便先看完结果。
cocos2d::Scene* CreateResultScene(bool won, const std::string& outcome, const std::string& details,
                                  const std::string& choice, const std::function<void()>& leave);
}  // uiutil 命名空间
