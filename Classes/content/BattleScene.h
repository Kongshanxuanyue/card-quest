#pragma once

#include <functional>
#include <string>

namespace cocos2d { class Scene; }

namespace core {

// 单机地图选定节点后调用。没有有效玩家、敌人或回调时返回 nullptr。
// 点击继续时调用一次 finish(won)。生命已写回 Run，普通或精英胜利的奖励已备好。
// 新版地图若创建失败，调用方须先 CancelFailedBattleStart() 再恢复地图。
// 调用方根据 won 和 Run::boss_floor() 切换奖励或结算场景。
cocos2d::Scene* CreateBattleScene(const std::function<void(bool)>& finish);

// 主机已选点。客户端只在收到首条有效 STATE 后进入，后续换页消息交给流程层。
cocos2d::Scene* CreateHostBattleScene(const std::function<void(bool)>& finish);
cocos2d::Scene* CreateClientBattleScene(const std::string& snapshot, int floor,
                                       const std::function<void(const std::string&)>& next);

}  // namespace core
