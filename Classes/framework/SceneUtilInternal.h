#pragma once

// ============================================================================
// 主责：D（内容与界面）
// 范围：D 内部头文件，不参与跨模块契约。只有 D 自己的菜单和奖励界面使用。
// ============================================================================

#include <functional>
#include <string>

#include "cocos2d.h"

namespace uiutil {

// 菜单和奖励页共用的宽按钮。调用方传入中心点和宽度，底板与点击范围会一起对齐。
cocos2d::MenuItemLabel* MakePanelButton(cocos2d::Node* parent, const std::string& text,
                                        cocos2d::Vec2 center, float width, cocos2d::Color4B color,
                                        const std::function<void()>& action);

// 小卡牌按钮（奖励三选一）
cocos2d::MenuItemLabel* MakeCardButton(cocos2d::Node* parent, int card_id,
                                       const cocos2d::Vec2& position,
                                       const std::function<void()>& on_click);

// 透明点击区域
cocos2d::MenuItemLabel* MakeHitArea(cocos2d::Node* parent, const cocos2d::Size& size,
                                    const cocos2d::Vec2& center,
                                    const std::function<void()>& on_click);

}  // uiutil 命名空间
