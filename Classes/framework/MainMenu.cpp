#include "GamePalette.h"
#include "MainMenu.h"

#include <algorithm>
#include <map>
#include <array>
#include <string>

#include "SceneUtil.h"
#include "SceneUtilInternal.h"
#include "content/Content.h"
#include "content/ContentInternal.h"
#include "world/Run.h"

namespace {
using namespace cocos2d;
using namespace palette;

Label* Text(Node* parent, const std::string& text, int size, float x, float y,
            Color3B color = kText, bool title = false) {
  auto label = title ? uiutil::MakeTitle(parent, text, size, {x, y}, color)
                     : uiutil::MakeLabel(parent, text, size, {x, y}, color);
  label->setAnchorPoint(Vec2::ANCHOR_MIDDLE_LEFT);
  return label;
}

void Backdrop(Scene* scene) {
  uiutil::MakePanel(scene, {960, 640}, {480, 320}, kInk);
  if (!FileUtils::getInstance()->isFileExist("practice/belfry.jpg")) return;
  auto art = Sprite::create("practice/belfry.jpg");
  if (!art) return;
  // 宽、高两个缩放比例取较大值，让背景等比铺满窗口。
  const auto size = art->getContentSize();
  art->setScale(std::max(960 / size.width, 640 / size.height));
  art->setPosition(480, 320);
  scene->addChild(art);
}

void DeckList(Node* parent, const core::CharacterDef& role, float x, float top, float width) {
  Text(parent, "初始牌组 · " + std::to_string(role.deck.size()) + " 张", 18, x, top, kCyan);
  // 总张数取自原始牌组。这里按编号合并重复项，让玩家可以逐行比较两位角色的起始牌。
  std::map<int, int> copies;
  for (int id : role.deck) ++copies[id];
  int row = 0;
  for (const auto& entry : copies) {
    const float y = top - 35 - 27 * row++;
    Text(parent, core::GetCard(entry.first).name, 18, x, y);
    auto count = Text(parent, "× " + std::to_string(entry.second), 17, x + width, y, kMuted);
    count->setAnchorPoint(Vec2::ANCHOR_MIDDLE_RIGHT);
  }
}

Node* CharacterPanel(Scene* scene, const core::CharacterDef& role, const StartSolo& start) {
  using namespace uiutil;
  const bool warden = role.id == core::CharacterId::kWarrior;
  auto pane = Node::create();
  scene->addChild(pane);
  Surface(pane, {872, 440}, {480, 292}, kPanel, 30, true);
  RoundedArt(pane, warden ? "practice/warden.jpg" : "practice/herbalist.jpg",
             {294, 306}, {221, 327}, 22);
  Text(pane, role.name, 43, 401, 466, kText, true);
  Text(pane, "初始生命  " + std::to_string(role.max_hp), 16, 404, 418, kCyan);
  Text(pane, warden ? "用盾换伤害，或留下护盾抵挡回击。" :
                      "用毒层换能量，或让余毒在回合末发作。", 18, 404, 378);
  MakePanel(pane, {469, 1}, {638, 347}, kLine);
  DeckList(pane, role, 405, 315, 460);
  // 两个角色共用同一个出发位置。选中的面板可见时，它的按钮才会收取点击。
  auto enter = MakePanelButton(pane, "以" + role.name + "出发", {221, 123}, 274, kPrimary,
      [id = role.id, start] { core::Run::Get().NewGame(id); start(id); });
  if (role.deck.empty()) {
    enter->setEnabled(false);
    Text(pane, "起始牌组为空，请检查卡表", 16, 405, 105, kOrange);
  }
  return pane;
}

Scene* CharacterSelect(const StartSolo& start) {
  using namespace uiutil;
  auto scene = Scene::create();
  PageGround(scene);
  BackButton(scene, [] { Director::getInstance()->popScene(); });
  Text(scene, "选择角色", 35, 96, 595, kText, true);
  Text(scene, "首战后可选一张牌，带着剩余生命挑战洪钟。", 17, 48, 544, kMuted);
  std::array<Node*, 2> panes = {{
      CharacterPanel(scene, core::TrialCharacter(core::CharacterId::kWarrior), start),
      CharacterPanel(scene, core::TrialCharacter(core::CharacterId::kPoisoner), start)}};
  panes[1]->setVisible(false);
  Surface(scene, {224, 48}, {803, 591}, kPanel, 24, true);
  auto active = Surface(scene, {106, 40}, {749, 591}, kSecondary, 20, true);
  auto choose = [panes, active](int index) {
    if (panes[index]->isVisible()) return;
    panes[1-index]->setVisible(false);
    panes[index]->setVisible(true);
    panes[index]->stopAllActions();
    panes[index]->setPosition(Vec2::ZERO);
    Reveal(panes[index], 9);
    const Vec2 target(index ? 857.f : 749.f, 591);
    active->stopAllActions();
    if (MotionEnabled()) active->runAction(EaseSineOut::create(MoveTo::create(.18f, target)));
    else active->setPosition(target);
  };
  MakeSegmentButton(scene, "守钟人", {749, 591}, 108, [choose] { choose(0); });
  MakeSegmentButton(scene, "雾药师", {857, 591}, 108, [choose] { choose(1); });
  Reveal(panes[0]);
  return scene;
}
}  // 匿名命名空间

// “开始冒险”在主菜单上方打开选人页，返回时会露出原菜单。“钟楼练习场”走单独的练习入口。
cocos2d::Scene* CreateMainMenu(const std::function<void()>& open_practice, const StartSolo& start,
                               const std::function<void()>& open_relic_demo) {
  auto scene = cocos2d::Scene::create();
  Backdrop(scene);
  // 渐暗的画面下沿承托标题。常用入口和两个练习入口共享悬浮栏，铜钟留在画面中心。
  auto shade = LayerGradient::create({9, 20, 32, 12}, {6, 14, 24, 228}, {0, -1});
  scene->addChild(shade);
  auto hero = Node::create();
  scene->addChild(hero);
  Text(hero, "单人卡组冒险", 20, 60, 299, kCyan);
  Text(hero, "雾钟塔", 82, 52, 230, kText, true);
  uiutil::Reveal(hero, 16);
  auto dock = Node::create();
  scene->addChild(dock);
  uiutil::Frost(dock, {864, 86}, {480, 92}, 38, {480, 320}, 960);
  uiutil::MakePanelButton(dock, "开始冒险    →", {206, 92}, 272, kPrimary, [start] {
    Director::getInstance()->pushScene(CharacterSelect(start));
  });
  const auto& roles = core::Characters();
  const bool ready = std::any_of(roles.begin(), roles.end(),
                                 [](const core::CharacterDef& role) { return !role.deck.empty(); });
  uiutil::MakeButton(dock, "钟楼练习场", {472, 92}, open_practice, 21)->setEnabled(ready);
  if (open_relic_demo && !core::GetCharacter(core::CharacterId::kPoisoner).deck.empty()) {
    uiutil::MakePanel(dock, {1, 25}, {617, 92}, {180, 212, 216, 105});
    uiutil::MakeButton(dock, "雾药师 · 遗物演练", {763, 92}, open_relic_demo, 20);
  }
  if (!ready) Text(scene, "请检查卡表 cards/cards.json", 16, 60, 155, kOrange);
  uiutil::Reveal(dock, 14);
  return scene;
}
