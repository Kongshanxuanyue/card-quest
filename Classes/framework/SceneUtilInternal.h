#pragma once

// ============================================================================
// 主责：D（内容与界面）
// 范围：D 内部头文件，不参与跨模块契约。只有 D 自己的菜单和奖励界面使用。
// ============================================================================

#include <functional>
#include <string>

#include "cocos2d.h"

namespace uiutil {

// 牌名和角色名使用宋体，正文与数值使用黑体，两款字体都跟随游戏分发。
cocos2d::Label* MakeTitle(cocos2d::Node* parent, const std::string& text, int size,
                          cocos2d::Vec2 position, cocos2d::Color3B color);

// 两种表面共用圆角；玻璃额外采样钟楼的模糊背景，文字和点击区域单独绘制。
cocos2d::Node* Surface(cocos2d::Node* parent, cocos2d::Size size, cocos2d::Vec2 center,
                       cocos2d::Color4B color, float radius, bool rim = false);
void Frost(cocos2d::Node* parent, cocos2d::Size size, cocos2d::Vec2 center, float radius,
           cocos2d::Vec2 art_center, float art_width);
void RoundedArt(cocos2d::Node* parent, const std::string& path, cocos2d::Size size,
                cocos2d::Vec2 center, float radius);
void PageGround(cocos2d::Node* parent);
bool MotionEnabled();
void Reveal(cocos2d::Node* node, float distance = 12);
void BackButton(cocos2d::Node* parent, const std::function<void()>& action);

// 固定宽度的胶囊选项，整段都能点击，文字对准背景的视觉中心。
cocos2d::MenuItemLabel* MakeSegmentButton(cocos2d::Node* parent, const std::string& text,
                                          cocos2d::Vec2 center, float width,
                                          const std::function<void()>& action);

// 菜单和奖励页共用的宽按钮。调用方传入中心点和宽度，底板与点击范围会一起对齐。
cocos2d::MenuItemLabel* MakePanelButton(cocos2d::Node* parent, const std::string& text,
                                        cocos2d::Vec2 center, float width, cocos2d::Color4B color,
                                        const std::function<void()>& action);
// 供同组选项切换薄荷绿与灰蓝两种外观，按钮的点击范围始终相同。
void SetPanelButtonSelected(cocos2d::MenuItemLabel* button, bool selected);

// 小卡牌按钮（奖励三选一）
cocos2d::MenuItemLabel* MakeCardButton(cocos2d::Node* parent, int card_id,
                                       const cocos2d::Vec2& position,
                                       const std::function<void()>& on_click);

// 透明点击区域
cocos2d::MenuItemLabel* MakeHitArea(cocos2d::Node* parent, const cocos2d::Size& size,
                                    const cocos2d::Vec2& center,
                                    const std::function<void()>& on_click);

}  // uiutil 命名空间
