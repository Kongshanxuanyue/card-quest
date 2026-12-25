#pragma once

#include <functional>

namespace cocos2d { class Scene; }

namespace core {

// 保留旧版菜单的回调入口。正式集成工程从 B 的 MenuScenes::createScene() 启动。
cocos2d::Scene* CreateAdventureMenu(const std::function<void()>& practice = {},
                                    const std::function<void()>& relic_demo = {});

// 选人并调用 Run::NewGame 后进入单机地图。地图管理非战斗房间和路线。
// 采用 D 的 pushScene 选人流程，结算后 popScene 返回原菜单。
cocos2d::Scene* CreateAdventureMap();

}  // namespace core
