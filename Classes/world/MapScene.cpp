#include "MapScene.h"

#include <algorithm>
#include <cmath>
#include "2d/CCClippingRectangleNode.h"
#include "MapSceneInternal.h"
#include "RunInternal.h"

#include "MapSymbols.h"
#include "ShopScene.h"
#include "EventScene.h"
#include "network/NetSession.h"
#include "framework/GamePalette.h"
#include "framework/RewardScene.h"
#include "framework/SceneUtil.h"
#include "framework/SceneUtilInternal.h"

namespace core {
namespace {
using namespace cocos2d;

const Color3B kLight(234, 240, 235);
const Color3B kMint(95, 241, 205);
const Color3B kGold(255, 202, 117);
const Color3B kMuted(174, 195, 209);
const Color3B kRed(242, 157, 153);
const Rect kViewport(0, 80, 960, 470);
constexpr float kPitch = 94.f;
constexpr float kDragPixels = 6.f;

Vec2 Position(const TowerMap& map, int floor, int index) {
  const auto& row = map[floor];
  const float gap = row.size() == 4 ? 194.f : 240.f;
  const float column = row.size() == 1 ? 0.f : row[index].column - (row.size() - 1) * .5f;
  return {480.f + gap * column, (floor + .5f) * kPitch};
}

Label* Text(Node* parent, const std::string& text, float size, Vec2 pos,
            Color3B color) {
  auto label = Label::createWithSystemFont(text, uiutil::kFont, size);
  label->setPosition(pos);
  label->setColor(color);
  parent->addChild(label);
  return label;
}

void DrawRoutes(Node* root, const Run& run) {
  auto ink = DrawNode::create();
  root->addChild(ink);
  const auto& map = run.map();
  for (int f = 0; f + 1 < run.floor_count(); ++f) {
    for (int i = 0; i < static_cast<int>(map[f].size()); ++i) {
      for (int j = 0; j < static_cast<int>(map[f + 1].size()); ++j) {
        if (!AreMapNodesConnected(map, f, i, j)) continue;
        const bool visited = run.visited_node(f) == i;
        const bool active = visited && f + 1 == run.floor() && run.CanEnterNode(j);
        const bool walked = visited && run.visited_node(f + 1) == j;
        const Vec2 a = Position(map, f, i);
        const Vec2 b = Position(map, f + 1, j);
        if (active || walked) {
          ink->drawSegment(a, b, 2.f, Color4F(active ? kMint : kGold));
        } else {
          const int steps = static_cast<int>(a.distance(b) / 13);
          for (int s = 0; s < steps; ++s) {
            ink->drawSegment(a.lerp(b, float(s) / steps), a.lerp(b, (s + .55f) / steps),
                             1.f, Color4F(.56f, .7f, .78f, .55f));
          }
        }
      }
    }
  }
}

float Radius(NodeType type) { return type == NodeType::kBoss ? 38.f : 30.f; }

void DrawStop(Node* root, Vec2 pos, NodeType type, bool active,
              bool visited, bool voted, bool client) {
  const bool boss = type == NodeType::kBoss;
  const auto color = active ? kMint : visited ? kGold : boss ? kRed : Color3B(103, 132, 150);
  const float r = Radius(type);
  auto ink = DrawNode::create();
  root->addChild(ink, 2);
  ink->setPosition(pos);
  auto disc = [ink](float radius, Color4F fill) {
    ink->drawSolidCircle(Vec2::ZERO, radius, 0, 48, fill);
  };
  disc(r + 3, Color4F(.035f, .07f, .1f, .92f));
  disc(r, Color4F(color));
  disc(r - (active || visited ? 3 : 1.5f),
       active ? Color4F(.045f, .23f, .23f, 1) : Color4F(.065f, .12f, .18f, 1));
  map_symbols::Draw(ink, Vec2::ZERO, type, boss ? 1.17f : .95f);
  if (active) {
    ink->drawTriangle({-r-15, 7}, {-r-6, 0}, {-r-15, -7}, Color4F(kMint));
  }
  if (visited) {
    ink->drawSolidCircle({22,-20}, 11, 0, 24, Color4F(kGold));
    ink->drawSegment({16,-20}, {21,-24}, 2, Color4F(palette::kInk));
    ink->drawSegment({21,-24}, {28,-16}, 2, Color4F(palette::kInk));
  }
  if (voted) {
    ink->drawSegment({r+9, -12}, {r+9, 17}, 1.6f, Color4F(kGold));
    ink->drawTriangle({r+9, 17}, {r+29, 10}, {r+9, 3}, Color4F(kGold));
    Text(ink, client ? "已推荐" : "队友推荐", 16, {r+44, -15}, kGold);
  }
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
  auto sky = LayerGradient::create(Color4B(12, 21, 42, 255), Color4B(29, 56, 75, 255));
  sky->setContentSize({960, 640});
  root->addChild(sky);
  uiutil::DecorateMap(root);
  content_ = Node::create();
  root->addChild(content_);
  if (client_) {
    Text(content_, "等待主机同步地图", 23, {480, 301}, kLight);
  } else {
    Render();
  }
}

// [C集成-07] C（刘建韬）：pushScene 返回后重新绑定输入并恢复 update。
void MapSceneBase::onEnter() {
  cocos2d::Scene::onEnter();
  // pushScene 进房间时 onExit 会移除监听并停掉 update，返回后要恢复。
  BindInput();
  scheduleUpdate();
}

void MapSceneBase::EnterBattle() {
  if (leaving_ || !enter_battle_) return;
  leaving_ = true;
  unscheduleUpdate();
  enter_battle_();
}

void MapSceneBase::Select(int index) {
  auto& run = Run::Get();
  if (!enter_battle_ || leaving_ || !run.CanEnterNode(index)) return;
  run.ChooseNode(index);
  if (run.chosen_node() == index && !run.CurrentEnemy().enemy_id.empty()) EnterBattle();
}

void MapSceneBase::Activate(int index) {
  if (leaving_ || index < 0 || !Run::Get().CanEnterNode(index)) return;
  auto& run = Run::Get();
  const auto type = run.map()[run.floor()][index].type;
  // [C集成-07] C（刘建韬）：单人仍可直接进房间；联机统一走推荐/随机选层，由 Select 处理。
  const bool solo_room = !client_ && run.players().size() == 1 &&
      (type == room::kShop || type == room::kEvent || type == room::kRest);
  if (solo_room) {
    OpenRoom(index, 0);
    return;
  }
  Select(index);
}

// [C集成-07] C（刘建韬）：按席位进入商店/事件/休息房间，双方各自结算。
bool MapSceneBase::OpenRoom(int index, int seat) {
  if (leaving_ || index < 0) return false;
  auto& run = Run::Get();
  if (!run.CanEnterNode(index)) return false;
  const auto type = run.map()[run.floor()][index].type;
  RoomScene* page = nullptr;
  if (type == room::kShop) page = ShopScene::create();
  else if (type == room::kEvent || type == room::kRest) page = EventScene::create();
  if (!page) return false;
  run.ChooseNode(index, seat);
  if (!run.room_ticket()) return false;
  leaving_ = true;
  page->Setup(run, false, seat, [this] {
    leaving_ = false;
    OnRoomClosed();
    Render();
  });
  Director::getInstance()->pushScene(page);
  return true;
}

// [C集成-07] C（刘建韬）：主机在随机选层后负责开启战斗。
void MapSceneBase::EnterBattleNode(int index) {
  auto& run = Run::Get();
  if (!run.CanEnterNode(index)) return;
  run.ChooseNode(index);
  if (run.chosen_node() == index && !run.CurrentEnemy().enemy_id.empty()) EnterBattle();
}

void MapSceneBase::ScrollTo(float offset) {
  Hover({-1, -1});
  offset_ = std::max(0.f, std::min(limit_, offset));
  const auto height = kViewport.size.height;
  board_->setPositionY(kViewport.getMinY() - offset_ +
                       std::max(0.f, height - Run::Get().floor_count() * kPitch) / 2);
  if (thumb_) {
    const float track = height - 32 - thumb_->getContentSize().height;
    thumb_->setPositionY(kViewport.getMinY() + 16 + track * offset_ / limit_);
  }
}

void MapSceneBase::Locate() {
  // 当前层下面保留一层，方便回顾刚走过的路线。
  ScrollTo((Run::Get().floor() - 1) * kPitch);
}

int MapSceneBase::NodeAt(Vec2 point, int& floor) const {
  if (!board_ || leaving_ || !kViewport.containsPoint(point)) return -1;
  const auto& run = Run::Get();
  const Vec2 local = point - board_->getPosition();
  floor = static_cast<int>(std::floor(local.y / kPitch));
  if (floor < 0 || floor >= run.floor_count()) return -1;
  const auto& row = run.map()[floor];
  for (int i = 0; i < static_cast<int>(row.size()); ++i) {
    if (local.distance(Position(run.map(), floor, i)) <= Radius(row[i].type) + 2) return i;
  }
  return -1;
}

int MapSceneBase::Hit(Vec2 point) const {
  int floor = -1;
  const int i = NodeAt(point, floor);
  return i >= 0 && floor == displayed_floor_ && floor == Run::Get().floor() &&
         Run::Get().CanEnterNode(i) ? i : -1;
}

void MapSceneBase::Hover(Vec2 point) {
  if (!board_) return;
  int f = -1;
  const int i = NodeAt(point, f);
  if (i == hover_index_ && (i < 0 || f == hover_floor_)) return;
  hover_index_ = i;
  hover_floor_ = f;
  focus_->clear();
  hint_->setVisible(i >= 0);
  if (i < 0) return;

  const auto& run = Run::Get();
  const auto& map = run.map();
  const auto type = map[f][i].type;
  const auto center = Position(map, f, i);
  const bool available = f == run.floor() && run.CanEnterNode(i);
  const auto color = Color4F(available ? kMint : Color3B(187, 211, 249));
  focus_->drawSolidCircle(center, Radius(type) + 6, 0, 48, color);
  if (f + 1 < run.floor_count()) {
    for (int j = 0; j < static_cast<int>(map[f + 1].size()); ++j) {
      if (!AreMapNodesConnected(map, f, i, j)) continue;
      const auto next = Position(map, f + 1, j);
      focus_->drawSegment(center, next, 2, color);
      focus_->drawSolidCircle(next, Radius(map[f + 1][j].type) + 5, 0, 48, color);
    }
  }

  const auto& symbol = map_symbols::Lookup(type);
  const char* status = run.visited_node(f) == i ? "已走过" :
      !available ? (f > run.floor() ? "后续楼层" : "不可达") :
      client_ ? "点击推荐" : "点击进入";
  std::string hint = std::string(symbol.label) + " · " + status;
  if (available && !run.players().empty()) {
    const auto payout = PreviewPayout(run.players().front(), type);
    if (payout.coins > 0) {
      hint += "\n胜利 +";
      hint += std::to_string(payout.coins) + " 铜钱";
      if (type == room::kElite) hint += payout.relic_ids.empty() ? "（替代）" : " 和遗物";
    }
  }
  hint_->setString(hint);
  // 推荐旗在节点右侧，悬停时避开它和相邻节点的推荐文字。
  const bool voted = available && run.vote_node() == i;
  const bool voteOnLeft = f == run.floor() && run.vote_node() == i - 1 && i > 0;
  const float side = voted || (center.x > 480 && !voteOnLeft) ? -1.f : 1.f;
  const float y = center.y + board_->getPositionY();
  const bool crowded = map[f].size() == 4;
  hint_->setScale(crowded ? .78f : 1.f);
  hint_->setPosition(center.x + side * (crowded ? 97 : 132), std::max(103.f, std::min(527.f, y)));
}

void MapSceneBase::HighlightKind(int index) {
  selected_kind_ = selected_kind_ == index ? -1 : index;
  RefreshHighlights();
}

void MapSceneBase::RefreshHighlights() {
  matches_->clear();
  for (int k = 0; k < static_cast<int>(legend_.size()); ++k) {
    legend_[k]->setColor(k == selected_kind_ ? kMint : kLight);
    legend_[k]->setScale(k == selected_kind_ ? 1.12f : 1.f);
  }
  if (selected_kind_ < 0) return;
  const auto& map = Run::Get().map();
  const auto& symbol = map_symbols::kSymbols[selected_kind_];
  for (int f = 0; f < static_cast<int>(map.size()); ++f) {
    for (int i = 0; i < static_cast<int>(map[f].size()); ++i) {
      if (map[f][i].type != symbol.type) continue;
      const auto pos = Position(map, f, i);
      const auto r = Radius(symbol.type);
      auto glow = Color4F(symbol.color);
      glow.a = .27f;
      matches_->drawSolidCircle(pos, r + 12, 0, 48, glow);
      matches_->drawSolidCircle(pos, r + 6, 0, 48, Color4F(symbol.color));
    }
  }
}

void MapSceneBase::BindInput() {
  auto mouse = EventListenerMouse::create();
  mouse->onMouseMove = [this](EventMouse* e) {
    Hover(content_->convertToNodeSpace({e->getCursorX(), e->getCursorY()}));
  };
  mouse->onMouseScroll = [this](EventMouse* e) {
    if (!board_ || leaving_ || limit_ == 0) return;
    const auto pos = content_->convertToNodeSpace({e->getCursorX(), e->getCursorY()});
    if (!kViewport.containsPoint(pos)) return;
    pressed_ = -1;
    ScrollTo(offset_ - e->getScrollY() * kPitch);
  };
  _eventDispatcher->addEventListenerWithSceneGraphPriority(mouse, content_);

  auto touch = EventListenerTouchOneByOne::create();
  touch->setSwallowTouches(true);
  touch->onTouchBegan = [this](Touch* t, Event*) {
    if (!board_ || leaving_) return false;
    start_ = content_->convertToNodeSpace(t->getLocation());
    if (!kViewport.containsPoint(start_)) return false;
    pressed_ = Hit(start_);
    start_offset_ = offset_;
    dragging_ = false;
    return true;
  };
  auto move = [this](Touch* t, Event*) {
    const auto now = content_->convertToNodeSpace(t->getLocation());
    const float scale = Director::getInstance()->getOpenGLView()->getScaleY();
    if (t->getLocation().distance(t->getStartLocation()) * scale > kDragPixels) {
      dragging_ = true;
      pressed_ = -1;
    }
    if (dragging_) ScrollTo(start_offset_ + start_.y - now.y);
  };
  touch->onTouchMoved = move;
  touch->onTouchEnded = [this, move](Touch* t, Event* e) {
    move(t, e);
    const int target = pressed_;
    pressed_ = -1;
    if (target >= 0 && target == Hit(content_->convertToNodeSpace(t->getLocation()))) {
      Activate(target);
    }
  };
  touch->onTouchCancelled = [this](Touch*, Event*) { pressed_ = -1; };
  _eventDispatcher->addEventListenerWithSceneGraphPriority(touch, content_);
}

void MapSceneBase::ShowModes() {
  if (leaving_ || client_ || Run::Get().players().size() != 1) return;
  pressed_ = -1;
  board_ = nullptr;
  legend_.clear();
  auto root = content_;
  root->removeAllChildren();
  uiutil::MakeTitle(root, "选择冒险模式", 34, {480, 561}, kLight);
  Text(root, "沿用当前角色，从第 1 层重新开始。开始后将清空本局进度。", 19, {480, 504}, kGold);
  auto option = [this, root](float x, Run::Layout layout, const std::string& title,
                             const std::string& desc, const std::string& note) {
    uiutil::Surface(root, {388, 315}, {x, 308}, palette::kPanel, 18, true);
    const bool quick = layout == Run::Layout::kQuick;
    map_symbols::Draw(root, {x, 410}, quick ? room::kElite : NodeType::kBoss, 1.35f);
    uiutil::MakeTitle(root, title, 28, {x, 342}, kLight);
    Text(root, desc, 19, {x, 293}, kMint);
    Text(root, note, 17, {x, 257}, kMuted);
    uiutil::MakePanelButton(root, quick ? "开始快速模式" : "开始十五层",
        {x, 201}, 226, palette::kPrimary, [this, layout] { StartMode(layout); });
  };
  option(267, Run::Layout::kQuick, "快速模式", "8 层固定路线 · 首领生命降低", "沿中路可体验全部六类房间");
  option(693, Run::Layout::kSeeded, "十五层冒险", "随机路线 · 标准首领", "每次开始使用新的地图种子");
  uiutil::MakePanelButton(root, "返回本局", {480, 77}, 198, palette::kSecondary, [this] { Render(); });
}

void MapSceneBase::StartMode(Run::Layout layout) {
  auto& run = Run::Get();
  if (leaving_ || board_ || client_ || run.players().size() != 1) return;
  run.StartTowerRun(run.players().front().id, layout == Run::Layout::kQuick ? kQuickSeed : 0, layout);
  displayed_floor_ = -1;
  Render();
}

void MapSceneBase::Render() {
  auto root = content_;
  pressed_ = -1;
  hover_index_ = -1;
  legend_.clear();
  root->removeAllChildren();
  const auto& run = Run::Get();
  const auto& players = run.players();
  const bool solo = players.size() == 1 && !client_;
  const auto& map = run.map();
  const int floor = run.floor();
  const int count = run.floor_count();
  if (displayed_floor_ < 0) selected_kind_ = -1;
  const bool changed = displayed_floor_ != floor;
  displayed_floor_ = floor;
  uiutil::MakePanel(root, {960, 90}, {480, 595}, palette::kGlass);
  uiutil::MakePanel(root, {960, 80}, {480, 40}, palette::kInk);
  if (run.tower_version()) {
    const auto title = run.tower_fallback() ? "固定回退" :
                       run.quick_mode() ? "快速模式" : "十五层冒险";
    Text(root, title, 23, {98, 612}, kLight);
    Text(root, "V" + std::to_string(run.tower_version()) + " 种子 " + std::to_string(run.seed()),
         15, {98, 577}, kGold);
  } else {
    Text(root, "冒险地图", 29, {98, 595}, kLight);
  }

  if (solo) {
    const auto& player = players.front();
    Text(root, player.name + "   HP " + std::to_string(player.hp) + "/" +
         std::to_string(player.max_hp), 20, {282, 595}, kMint);
    Text(root, "铜钱 " + std::to_string(player.coins), 19, {451, 595}, kGold);
    Text(root, "遗物 " + std::to_string(player.relics.size()), 19, {559, 595}, kLight);
    uiutil::MakePanelButton(root, "牌组  " + std::to_string(player.deck.size()),
        {694, 595}, 130, palette::kSecondary, [this] {
          if (!leaving_) Director::getInstance()->pushScene(
              uiutil::CreateDeckScene(Run::Get().players().front().deck));
        });
    uiutil::MakePanelButton(root, "退出本局",
        {855, 595}, 140, palette::kSecondary, [this] {
          if (leaving_) return;
          Run::Get().Reset();
          Director::getInstance()->popScene();
        });
  } else {
    for (std::size_t i = 0; i < players.size(); ++i) {
      const auto& player = players[i];
      const float x = 360.f + i * 375.f;
      Text(root, player.name + "   HP " + std::to_string(player.hp) + "/" +
           std::to_string(player.max_hp), 20, {x, 612}, kMint);
      Text(root, "铜钱 " + std::to_string(player.coins) + "    牌组 " +
           std::to_string(player.deck.size()) + "    遗物 " +
           std::to_string(player.relics.size()), 17, {x, 578}, kMuted);
    }
  }

  auto clip = ClippingRectangleNode::create(kViewport);
  root->addChild(clip);
  board_ = Node::create();
  clip->addChild(board_);
  DrawRoutes(board_, run);
  matches_ = DrawNode::create();
  focus_ = DrawNode::create();
  board_->addChild(matches_, 1);
  board_->addChild(focus_, 1);
  hint_ = Text(root, "", 17, Vec2::ZERO, kLight);
  hint_->setVisible(false);
  hint_->enableOutline(Color4B(7, 17, 26, 255), 2);
  for (int f = 0; f < count; ++f) {
    const float y = (f + .5f) * kPitch;
    const bool current = f == floor;
    if (current) uiutil::MakePanel(board_, {936, 76}, {480, y}, {65, 223, 194, 18});
    Text(board_, "第 " + std::to_string(f + 1) + " 层", 19, {72, y}, current ? kMint : kMuted);
    for (int i = 0; i < static_cast<int>(map[f].size()); ++i) {
      const bool active = current && run.CanEnterNode(i);
      const auto pos = Position(map, f, i);
      DrawStop(board_, pos, map[f][i].type, active, run.visited_node(f) == i,
               active && run.vote_node() == i, client_);
      if (active && solo && map[f][i].type == room::kElite) {
        const auto payout = PreviewPayout(players.front(), room::kElite);
        if (payout.relic_ids.empty()) {
          const auto message = std::string("遗物已齐 · 共 ") + std::to_string(payout.coins) + " 铜钱";
          auto badge = Text(board_, message, 15, {pos.x, pos.y - 38}, kGold);
          badge->enableOutline(Color4B(7, 17, 26, 255), 2);
          badge->setLocalZOrder(5);
        }
      }
    }
  }

  const float height = kViewport.size.height;
  limit_ = std::max(0.f, count * kPitch - height);
  thumb_ = nullptr;
  if (limit_ > 0) {
    uiutil::MakePanel(root, {3, height - 32}, {938, kViewport.getMidY()}, palette::kLine);
    thumb_ = LayerColor::create(Color4B(kMint), 5, (height - 32) * height / (height + limit_));
    thumb_->setPositionX(936);
    root->addChild(thumb_);
  }
  if (changed) Locate();
  else ScrollTo(offset_);

  Text(root, "第 " + std::to_string(floor + 1) + " / " + std::to_string(count) +
       " 层", 20, {78, 53}, kLight);
  Text(root, "点击图例高亮", 15, {78, 25}, kMuted);
  auto legend = Menu::create();
  legend->setPosition(Vec2::ZERO);
  root->addChild(legend);
  for (const auto& symbol : map_symbols::kSymbols) {
    const int k = static_cast<int>(legend_.size());
    auto item = MenuItem::create([this, k](Ref*) { HighlightKind(k); });
    item->setContentSize({56, 74});
    item->setPosition({176.f + k * 56.f, 40});
    legend->addChild(item);
    map_symbols::Draw(item, {28, 51}, symbol.type, .67f);
    legend_.push_back(Text(item, symbol.label, 16, {28, 18}, kLight));
  }
  RefreshHighlights();
  if (solo) {
    uiutil::MakePanelButton(root, "切换模式", {645, 40}, 155, palette::kPrimary,
                            [this] { ShowModes(); });
  } else {
    const auto hint = client_ ? "点击节点推荐路线" : "点击节点确认路线";
    Text(root, hint, 17, {645, 40}, kMuted);
  }
  uiutil::MakePanelButton(root, "定位当前层", {870, 40}, 143, palette::kSecondary,
                          [this] { Locate(); });
}

cocos2d::Scene* CreateMapScene(const std::function<void()>& enter_battle) {
  auto scene = MapSceneBase::create();
  if (scene) scene->Setup(enter_battle, false);
  return scene;
}

}  // namespace core
