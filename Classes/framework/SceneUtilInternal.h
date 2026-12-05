#pragma once

// ============================================================================
// 主责：D（内容与界面）
// 范围：D 内部头文件，不参与跨模块契约。只有 D 自己的菜单和奖励界面使用。
// ============================================================================

#include <functional>

#include "cocos2d.h"

namespace uiutil {

// 小卡牌按钮（奖励三选一）
cocos2d::MenuItemLabel* MakeCardButton(cocos2d::Node* parent, int card_id,
                                       const cocos2d::Vec2& position,
                                       const std::function<void()>& on_click);

// 透明点击区域
cocos2d::MenuItemLabel* MakeHitArea(cocos2d::Node* parent, const cocos2d::Size& size,
                                    const cocos2d::Vec2& center,
                                    const std::function<void()>& on_click);

}  // namespace uiutil
