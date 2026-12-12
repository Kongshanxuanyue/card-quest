#pragma once

#include <functional>
#include "content/Types.h"

namespace cocos2d {
class Scene;
}

// 玩家确认角色后，菜单把角色编号传给这个回调。调用方决定接下来进入哪个场景。
using StartSolo = std::function<void(core::CharacterId)>;
// 由启动程序传入大厅入口。省略回调时，该入口显示为不可用。
cocos2d::Scene* CreateMainMenu(const std::function<void()>& open_practice,
                               const StartSolo& start_solo,
                               const std::function<void()>& open_relic_demo = {},
                               const std::function<void()>& open_lobby = {});
