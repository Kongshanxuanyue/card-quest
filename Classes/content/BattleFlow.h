#pragma once

#include <functional>

namespace cocos2d { class Scene; }

namespace core {

// 作为启动场景使用。可以沿用 D 的两个演练回调。
cocos2d::Scene* CreateAdventureMenu(const std::function<void()>& practice = {},
                                    const std::function<void()>& relic_demo = {});

// 已有主菜单选人并调用 Run::NewGame 后，也可直接进入单机地图。
// 采用 D 的 pushScene 选人流程，结算后 popScene 返回原菜单。
cocos2d::Scene* CreateAdventureMap();

}  // namespace core
