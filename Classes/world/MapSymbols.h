#pragma once

#include <initializer_list>
#include "cocos2d.h"
#include "Run.h"

// 图例与地图共用同一套图形。绘制接口只接收房间类别，不读取敌人数据。
namespace core {
namespace map_symbols {

struct Symbol {
  NodeType type;
  const char* label;
  cocos2d::Color3B color;
};

const Symbol kSymbols[] = {
    {NodeType::kBattle, "战斗", {213, 228, 239}},
    {room::kElite, "精英", {255, 127, 100}},
    {room::kShop, "商店", {255, 203, 99}},
    {room::kEvent, "事件", {201, 169, 255}},
    {room::kRest, "休息", {113, 229, 201}},
    {NodeType::kBoss, "首领", {253, 141, 166}},
};

inline const Symbol& Lookup(NodeType type) {
  for (const auto& item : kSymbols) if (item.type == type) return item;
  return kSymbols[0];
}

// 使用中心在 (0,0) 的局部坐标，所有轮廓在缩小后的图例中也能辨认。
inline void Draw(cocos2d::Node* parent, cocos2d::Vec2 pos, NodeType type, float scale) {
  using namespace cocos2d;
  auto d = DrawNode::create();
  d->setPosition(pos);
  d->setScale(scale);
  parent->addChild(d);
  const Color4F ink(.045f, .095f, .14f, 1);
  const Color4F c(Lookup(type).color);
  const Color4F light(1, .95f, .76f, 1);
  auto disk = [d](Vec2 p, float r, Color4F color) {
    d->drawSolidCircle(p, r, 0, 32, color);
  };
  auto shape = [d](std::initializer_list<Vec2> points, Color4F color) {
    d->drawSolidPoly(points.begin(), static_cast<int>(points.size()), color);
  };

  if (type == NodeType::kBattle || type == room::kElite) {
    const bool elite = type == room::kElite;
    if (!elite) d->drawTriangle({-6, 9}, {1, 25}, {6, 9}, c);
    for (int sign : {-1, 1}) {
      const float s = static_cast<float>(sign);
      if (elite) {
        shape({{s*7, 8}, {s*17, 17}, {s*23, 24}, {s*21, 8}, {s*14, 2}}, c);
      } else {
        d->drawTriangle({s*10, 7}, {s*23, 13}, {s*16, -3}, c);
      }
    }
    shape({{-17, 5}, {0, 14}, {17, 5}, {13, -10}, {0, -21}, {-13, -10}}, c);
    for (int sign : {-1, 1}) {
      const float s = static_cast<float>(sign);
      shape({{s*14, 4}, {s*2, -1}, {s*4, -6}, {s*11, -4}}, ink);
      d->drawTriangle({s*12, -8}, {s*6, -11}, {s*10, -19}, light);
    }
    d->drawTriangle({-3, -11}, {3, -11}, {0, -7}, ink);
    if (elite) {
      disk({0, 8}, 4, ink);
      disk({0, 8}, 2.5f, light);
    }
  } else if (type == room::kShop) {
    disk({6, 5}, 16, c);
    disk({6, 5}, 13, ink);
    disk({-4, -3}, 18, ink);
    disk({-4, -3}, 16, c);
    disk({-4, -3}, 13, ink);
    disk({-4, -3}, 11, c);
    d->drawSolidRect({-9, -8}, {1, 2}, ink);
    d->drawSegment({10, -9}, {16, -18}, 2, c);
    d->drawSegment({13, -7}, {20, -14}, 2, c);
  } else if (type == room::kEvent) {
    d->setRotation(12);
    shape({{-14, -21}, {-14, 21}, {8, 21}, {14, 15}, {14, -21}}, c);
    d->drawTriangle({8, 21}, {8, 14}, {14, 14}, ink);
    d->drawSolidRect({-10, 15}, {4, 17}, ink);
    disk({0, 5}, 8, ink);
    disk({0, 5}, 4, c);
    d->drawSolidRect({-9, -4}, {0, 5}, c);
    d->drawSegment({4, 0}, {0, -4}, 2, ink);
    d->drawSegment({0, -4}, {0, -7}, 2, ink);
    disk({0, -13}, 2.5f, ink);
  } else if (type == room::kRest) {
    shape({{-19, -5}, {19, -5}, {10, -15}, {-10, -15}}, c);
    d->drawSegment({-10, -19}, {10, -19}, 2, c);
    shape({{-13, -2}, {-14, 12}, {-3, 5}, {1, -2}}, c);
    shape({{-8, -2}, {-6, 10}, {4, 24}, {7, 6}, {4, -2}}, c);
    d->drawTriangle({0, -2}, {16, 13}, {12, -2}, c);
    d->drawTriangle({-5, -2}, {1, 10}, {5, -2}, light);
  } else if (type == NodeType::kBoss) {
    disk({0, 17}, 6, c);
    disk({0, 17}, 3, ink);
    disk({0, 2}, 15, c);
    shape({{-15, 2}, {15, 2}, {18, -10}, {-18, -10}}, c);
    d->drawSegment({-20, -14}, {20, -14}, 2, c);
    disk({0, -18}, 4, c);
    d->drawSegment({-12, 5}, {12, 5}, 1.5f, ink);
    d->drawSegment({4, 15}, {-3, 0}, 2, ink);
    d->drawSegment({-3, 0}, {4, 0}, 2, ink);
    d->drawSegment({4, 0}, {-3, -15}, 2, ink);
    for (float s : {-1.f, 1.f}) {
      for (int i = 0; i < 3; ++i) {
        Vec2 link(s * (16 + i*4), 10.f + i*4);
        disk(link, 3.3f, c);
        disk(link, 1.5f, ink);
      }
    }
  }
}

}  // namespace map_symbols
}  // namespace core
