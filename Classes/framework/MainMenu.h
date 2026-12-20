#pragma once

#include <functional>
#include "content/Types.h"

namespace cocos2d {
class Scene;
}

// 选人页调用 NewGame 后再通知调用方进入地图，每局只初始化一次。
using StartSolo = std::function<void(core::CharacterId)>;
// 由启动程序传入大厅入口。省略回调时，该入口显示为不可用。
cocos2d::Scene* CreateMainMenu(const std::function<void()>& open_cards,
                               const StartSolo& start_solo,
                               const std::function<void()>& open_relics = {},
                               const std::function<void()>& open_lobby = {});

// 大厅由网络模块创建，进入场景时补充布局和连接状态。
void DecorateLobby(cocos2d::Scene* scene);
