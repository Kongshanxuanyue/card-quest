#pragma once

namespace cocos2d { class Scene; }

namespace MenuScenes {

// 启动时作为根场景。单机选角和图鉴保留菜单栈，联机返回时重建菜单。
cocos2d::Scene* createScene();

}  // namespace MenuScenes
