#pragma once

#include <functional>
#include "content/Types.h"

namespace cocos2d {
class Scene;
}

// 玩家确认角色后，菜单把角色编号传给这个回调。调用方决定接下来进入哪个场景。
using StartSolo = std::function<void(core::CharacterId)>;
cocos2d::Scene* CreateMainMenu(const std::function<void()>& open_practice,
                               const StartSolo& start_solo,
                               const std::function<void()>& open_relic_demo = {});
