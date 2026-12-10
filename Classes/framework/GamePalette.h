#pragma once

#include "cocos2d.h"

// 战场、牌册和菜单共用：青色表示操作与技能，橙色表示攻击，暗底承托文字。
namespace palette {
const cocos2d::Color3B kText(242, 247, 250), kMuted(183, 199, 209);
const cocos2d::Color3B kCyan(146, 239, 220), kOrange(255, 162, 102);
const cocos2d::Color4B kInk(13, 20, 30, 255), kPanel(31, 44, 59, 255);
const cocos2d::Color4B kGlass(20, 35, 46, 181), kLine(60, 89, 104, 255);
const cocos2d::Color4B kPrimary(157, 244, 221, 255), kSecondary(61, 81, 94, 198);
const cocos2d::Color4B kArtGround(5, 6, 24, 255);
}  // namespace palette
