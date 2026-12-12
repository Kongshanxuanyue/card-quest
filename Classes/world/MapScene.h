#pragma once

#include <functional>

namespace cocos2d { class Scene; }

namespace core {

// 选路通过后调用 enter_battle，战斗场景从 Run 读取敌人和玩家。
cocos2d::Scene* CreateMapScene(const std::function<void()>& enter_battle);

}  // namespace core
