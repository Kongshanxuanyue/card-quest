#pragma once

#include <functional>
#include <string>

#include "cocos2d.h"
#include "content/Types.h"

namespace uiutil {

// 牌名和角色名使用宋体，正文与数值使用黑体，两款字体都随游戏分发。
cocos2d::Label* MakeTitle(cocos2d::Node* parent, const std::string& text, int size,
                          cocos2d::Vec2 position, cocos2d::Color3B color);

// 传入文本框大小时，长说明自动缩小，避免盖住相邻按钮。
cocos2d::Label* MakeLeftLabel(cocos2d::Node* parent, const std::string& text, int size,
                              float x, float y, const cocos2d::Color3B& color,
                              cocos2d::Size box = {});

// 两种表面共用圆角；玻璃额外采样钟楼的模糊背景，文字和点击区域单独绘制。
cocos2d::Node* Surface(cocos2d::Node* parent, cocos2d::Size size, cocos2d::Vec2 center,
                       cocos2d::Color4B color, float radius, bool rim = false);
void Frost(cocos2d::Node* parent, cocos2d::Size size, cocos2d::Vec2 center, float radius,
           cocos2d::Vec2 art_center, float art_width);
void RoundedArt(cocos2d::Node* parent, const std::string& path, cocos2d::Size size,
                cocos2d::Vec2 center, float radius, bool align_top = false);
void Portrait(cocos2d::Node* parent, const std::string& name, float edge, cocos2d::Vec2 center);
void DecorateMap(cocos2d::Node* root);
void PageGround(cocos2d::Node* parent);
void Belfry(cocos2d::Node* parent, cocos2d::Vec2 center, float scale = 1, unsigned char opacity = 255);
bool MotionEnabled();
void Reveal(cocos2d::Node* node, float distance = 12);
void BackButton(cocos2d::Node* parent, const std::function<void()>& action);

// 选人页和牌册共用两段式切换按钮，标记与文字共用同一个中心点。
void MakeRoleTabs(cocos2d::Node* parent, cocos2d::Vec2 center, float width, core::CharacterId active,
                  const std::function<void(core::CharacterId)>& choose);

// 菜单和奖励页共用的宽按钮。调用方传入中心点和宽度，底板与点击范围会一起对齐。
cocos2d::MenuItemLabel* MakePanelButton(cocos2d::Node* parent, const std::string& text,
                                        cocos2d::Vec2 center, float width, cocos2d::Color4B color,
                                        const std::function<void()>& action);
// 供同组选项切换薄荷绿与灰蓝两种外观，按钮的点击范围始终相同。
void SetPanelButtonSelected(cocos2d::MenuItemLabel* button, bool selected);

}  // uiutil 命名空间
