#pragma once

#include <functional>

namespace cocos2d { class Scene; }

namespace core {

// 选路通过后调用 enter_battle，战斗场景从 Run 读取敌人和玩家。
cocos2d::Scene* CreateMapScene(const std::function<void()>& enter_battle);

// 联机入口在 MapSceneNet.cpp。主机决定路线，客户端仅推荐，收到 BATTLE 后
// 调用 enter_battle。客户端回调负责接收紧随其后的首条 STATE。
cocos2d::Scene* CreateMapScene(bool host, const std::function<void()>& enter_battle);

}  // namespace core
