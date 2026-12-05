#pragma once

// ============================================================================
// 主责：D（内容与界面）
// 范围：函数签名跨模块固定；控件外观、间距和颜色由 D 自由决定。
// D 内部用的 MakeCardButton / MakeHitArea 在 SceneUtilInternal.h。
// 说明：无状态 UI 工厂。所有函数会自动把控件加到 parent 上，
//       返回指针只在当前场景内使用，不要跨场景保存。
// ============================================================================

#include <functional>
#include <string>

#include "cocos2d.h"

namespace uiutil {

constexpr const char* kFont = "Microsoft YaHei";

// 带扩大点击区域的文字按钮（自动 addChild 到 parent）
cocos2d::MenuItemLabel* MakeButton(cocos2d::Node* parent, const std::string& text,
                                   const cocos2d::Vec2& position,
                                   const std::function<void()>& on_click, int size);
// 文字标签（自动 addChild 到 parent）
cocos2d::Label* MakeLabel(cocos2d::Node* parent, const std::string& text, int size,
                          const cocos2d::Vec2& position,
                          const cocos2d::Color3B& color = cocos2d::Color3B::WHITE);

// 纯色面板
cocos2d::LayerColor* MakePanel(cocos2d::Node* parent, const cocos2d::Size& size,
                               const cocos2d::Vec2& center, const cocos2d::Color4B& color);
// 战斗大手牌
cocos2d::MenuItemLabel* MakeBigCardButton(cocos2d::Node* parent, int card_id,
                                          const cocos2d::Vec2& position,
                                          const std::function<void()>& on_click, bool enabled,
                                          const std::string& extra);

}  // namespace uiutil
