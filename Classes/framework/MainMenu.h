#pragma once

#include <functional>
#include "content/Types.h"

namespace cocos2d {
class Scene;
}

// 玩家确认角色后，菜单把角色编号传给这个回调。调用方决定接下来进入哪个场景。
using StartSolo = std::function<void(core::CharacterId)>;
// C 的大厅场景就绪后由主程序传入 open_lobby；单人试玩省略它时，菜单会说明房间功能的状态。
cocos2d::Scene* CreateMainMenu(const std::function<void()>& open_practice,
                               const StartSolo& start_solo,
                               const std::function<void()>& open_relic_demo = {},
                               const std::function<void()>& open_lobby = {});
