#pragma once

namespace cocos2d { class Scene; }

namespace uiutil {
// 图鉴只读内容表，打开和切换角色都不会创建冒险。
cocos2d::Scene* CreateCardGallery();
cocos2d::Scene* CreateRelicGallery();
}  // uiutil 命名空间
