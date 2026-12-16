#pragma once

#include <functional>

namespace cocos2d { class Scene; }

namespace core {

// 单机地图选定节点后调用。没有有效玩家、敌人或回调时返回 nullptr。
// 点击继续时调用 finish(won)，此时生命已写回 Run，普通胜利的奖励已备好。
// 调用方根据 won 和 Run::boss_floor() 切换奖励或结算场景。
cocos2d::Scene* CreateBattleScene(const std::function<void(bool)>& finish);

}  // namespace core
