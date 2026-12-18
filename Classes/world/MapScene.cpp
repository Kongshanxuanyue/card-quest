#include "MapScene.h"

#include <algorithm>

#include "MapSceneInternal.h"
#include "RunInternal.h"
#include "content/Content.h"
#include "framework/SceneUtil.h"

namespace core {
namespace {
using namespace cocos2d;

const Color3B kLight(234, 240, 235);
const Color3B kMint(95, 241, 205);
const Color3B kGold(255, 202, 117);
const Color3B kMuted(147, 172, 194);
const Color3B kLine(60, 82, 107);

Vec2 Position(int floor, int index, int count) {
  return {138.f + 224.f * floor, 301.f + 71.f * (count - 1 - 2 * index)};
}

Label* Text(Node* parent, const std::string& text, float size, Vec2 pos,
            Color3B color) {
  auto label = Label::createWithSystemFont(text, uiutil::kFont, size);
  label->setPosition(pos);
  label->setColor(color);
  parent->addChild(label);
  return label;
}

void DrawSky(Node* root) {
  auto sky = LayerGradient::create(Color4B(12, 21, 42, 255),
                                   Color4B(29, 56, 75, 255));
  sky->setContentSize({960, 640});
  root->addChild(sky);
  auto ink = DrawNode::create();
  root->addChild(ink);
  for (int i = 1; i <= 140; ++i) {
    ink->drawDot({float(i * 227 % 960), float(i * i * 43 % 640)},
                 i % 7 == 0 ? 1.4f : .7f, Color4F(.65f, .85f, 1, .34f));
  }
  for (int i = 0; i < 12; ++i) {
    const float x = i * 94.f;
    ink->drawTriangle({x - 146, 0}, {x, 76.f + (i * 53 % 76)},
                      {x + 146, 0}, Color4F(.06f, .115f, .18f, .55f));
  }
  ink->drawLine({40, 551}, {920, 551}, Color4F(kLine));
  ink->drawSolidRect({0, 0}, {960, 74}, Color4F(.04f, .08f, .14f, 1));
}

void DrawRoutes(Node* root, const Run& run) {
  auto ink = DrawNode::create();
  root->addChild(ink);
  const auto& map = run.map();
  for (int f = 0; f + 1 < run.floor_count(); ++f) {
    const int count = static_cast<int>(map[f].size());
    const int next = static_cast<int>(map[f + 1].size());
    for (int i = 0; i < count; ++i) {
      for (int j = 0; j < next; ++j) {
        if (!AreMapNodesConnected(map, f, i, j)) continue;
        const bool visited = run.visited_node(f) == i;
        const bool active = visited && f + 1 == run.floor() && run.CanEnterNode(j);
        const bool walked = visited && run.visited_node(f + 1) == j;
        const Vec2 a = Position(f, i, count);
        const Vec2 b = Position(f + 1, j, next);
        if (active || walked) {
          ink->drawSegment(a, b, 1.8f, Color4F(active ? kMint : kGold));
        } else {
          for (int step = 0; step < 24; step += 2) {
            ink->drawSegment(a.lerp(b, step / 24.f), a.lerp(b, (step + 1) / 24.f),
                             1, Color4F(kLine));
          }
        }
      }
    }
  }
}

void DrawStop(Node* root, Vec2 pos, const MapNode& node, bool active,
              bool visited, bool voted, bool client) {
  const bool boss = node.type == NodeType::kBoss;
  const auto color = active ? kMint : visited ? kGold : boss ? Color3B(226, 154, 166) : kMuted;
  auto ink = DrawNode::create();
  root->addChild(ink);
  ink->setPosition(pos);
  const Vec2 outline[] = {{-79, 0}, {-61, 29}, {61, 29}, {79, 0},
                          {61, -29}, {-61, -29}};
  const Color4F fill = active ? Color4F(.06f, .27f, .29f, 1) : Color4F(.07f, .13f, .21f, 1);
  ink->drawPolygon(outline, 6, fill, active ? 2.f : 1.f, Color4F(color));
  if (active) {
    ink->drawTriangle({51, 6}, {58, 0}, {51, -6}, Color4F(kMint));
  }
  if (visited) {
    ink->drawSegment({-57, 0}, {-52, -5}, 2, Color4F(kGold));
    ink->drawSegment({-52, -5}, {-43, 6}, 2, Color4F(kGold));
  }
  const auto& enemy = GetEnemy(node.enemy_id);
  auto name = Text(root, enemy.name.empty() ? node.enemy_id : enemy.name,
                   19, pos, active ? kLight : color);
  if (name->getContentSize().width > 82) name->setScale(82 / name->getContentSize().width);
  if (voted) Text(root, client ? "已推荐" : "队友推荐", 15, pos + Vec2(0, 45), kGold);
}

}  // namespace

void MapSceneBase::Setup(const std::function<void()>& enter_battle, bool client) {
  enter_battle_ = enter_battle;
  client_ = client;
  auto root = Node::create();
  const auto director = Director::getInstance();
  const auto size = director->getVisibleSize();
  root->setContentSize({960, 640});
  root->setAnchorPoint({.5f, .5f});
  root->setScale(std::min(size.width / 960, size.height / 640));
  root->setPosition(director->getVisibleOrigin() + Vec2(size.width / 2, size.height / 2));
  addChild(root);
  DrawSky(root);
  Text(root, "冒险地图", 31, {109, 598}, kLight);
  content_ = Node::create();
  root->addChild(content_);
  if (client_) {
    Text(content_, "等待主机同步地图", 23, {480, 301}, kLight);
  } else {
    Render();
  }
}

void MapSceneBase::EnterBattle() {
  if (leaving_ || !enter_battle_) return;
  leaving_ = true;
  unscheduleUpdate();
  if (menu_) menu_->setEnabled(false);
  enter_battle_();
}

void MapSceneBase::Select(int index) {
  auto& run = Run::Get();
  if (!enter_battle_ || leaving_ || !run.CanEnterNode(index)) return;
  run.ChooseNode(index);
  if (run.chosen_node() == index && !run.CurrentEnemy().enemy_id.empty()) {
    EnterBattle();
  }
}

void MapSceneBase::Render() {
  auto root = content_;
  root->removeAllChildren();
  const auto& run = Run::Get();
  Text(root, "第 " + std::to_string(run.floor() + 1) + " / " +
       std::to_string(run.floor_count()) + " 层", 19, {244, 595}, kMint);
  float x = 915;
  for (const auto& player : run.players()) {
    auto status = Text(root, player.name + "   HP " + std::to_string(player.hp) +
                       " / " + std::to_string(player.max_hp), 17, {x, 595}, kLight);
    status->setAnchorPoint({1, .5f});
    x -= status->getContentSize().width + 28;
  }

  DrawRoutes(root, run);
  auto menu = Menu::create();
  menu_ = menu;
  menu->setPosition(Vec2::ZERO);
  root->addChild(menu, 1);
  for (int f = 0; f < run.floor_count(); ++f) {
    const auto& nodes = run.map()[f];
    const int count = static_cast<int>(nodes.size());
    const auto title = "第 " + std::to_string(f + 1) + " 层" +
                       (f == run.floor_count() - 1 ? "  ·  首领" : "");
    Text(root, title, 18, {Position(f, 0, count).x, 519}, f == run.floor() ? kMint : kMuted);
    for (int i = 0; i < count; ++i) {
      const Vec2 pos = Position(f, i, count);
      const bool active = f == run.floor() && run.CanEnterNode(i);
      DrawStop(root, pos, nodes[i], active, run.visited_node(f) == i,
               active && run.vote_node() == i, client_);
      if (!active) continue;
      auto item = MenuItem::create([this, f, i](Ref*) {
        const auto& current = Run::Get();
        if (leaving_ || current.floor() != f || !current.CanEnterNode(i)) return;
        Select(i);
      });
      item->setContentSize({146, 58});
      item->setPosition(pos);
      menu->addChild(item);
    }
  }
  Text(root, client_ ? "点击节点推荐路线，等待主机选定" : "点击亮起的节点进入战斗",
       18, {190, 37}, kLight);
  Text(root, "可进入", 16, {510, 37}, kMint);
  Text(root, "已走过", 16, {620, 37}, kGold);
  Text(root, "暂不可达", 16, {751, 37}, kMuted);
  Text(root, "首领", 16, {875, 37}, Color3B(226, 154, 166));
}

cocos2d::Scene* CreateMapScene(const std::function<void()>& enter_battle) {
  auto scene = MapSceneBase::create();
  if (scene) scene->Setup(enter_battle, false);
  return scene;
}

}  // namespace core
