#include "MainMenu.h"

#include <algorithm>
#include <array>
#include <map>
#include <string>
#include <vector>

#include "GamePalette.h"
#include "SceneUtil.h"
#include "SceneUtilInternal.h"
#include "content/Content.h"
#include "content/ContentInternal.h"
#include "world/Run.h"

namespace {
using namespace cocos2d;
using namespace palette;

void DeckList(Node* parent, const core::CharacterDef& role, float x, float top, float width) {
  uiutil::MakeLeftLabel(parent, "初始牌组 · " + std::to_string(role.deck.size()) + " 张", 18, x, top, kCyan);
  // 总张数取自原始牌组。这里按编号合并重复项，让玩家可以逐行比较两位角色的起始牌。
  std::map<int, int> copies;
  for (int id : role.deck) ++copies[id];
  int row = 0;
  for (const auto& entry : copies) {
    const float y = top - 35 - 27 * row++;
    uiutil::RoundedArt(parent, core::CardArtPath(entry.first), {24, 24}, {x + 12, y - 2}, 5);
    uiutil::MakeLeftLabel(parent, core::GetCard(entry.first).name, 17, x + 35, y, kText);
    auto count = uiutil::MakeLeftLabel(parent, "× " + std::to_string(entry.second), 17, x + width, y, kMuted);
    count->setAnchorPoint(Vec2::ANCHOR_MIDDLE_RIGHT);
  }
}

Node* CharacterPanel(Scene* scene, const core::CharacterDef& role, const StartSolo& start) {
  using namespace uiutil;
  const bool warden = role.id == core::CharacterId::kWarrior;
  auto pane = Node::create();
  scene->addChild(pane);
  Frost(pane, {872, 440}, {480, 292}, 30, {480, 320}, 960);
  RoundedArt(pane, warden ? "ui/warden.jpg" : "ui/herbalist.jpg",
             {294, 306}, {221, 327}, 22);
  uiutil::MakeLeftLabel(pane, role.name, 43, 401, 466, kText);
  uiutil::MakeLeftLabel(pane, "初始生命  " + std::to_string(role.max_hp), 16, 404, 418, kCyan);
  const auto style = warden ? "用架盾抵挡攻击，用撞钟步攻守兼备。" : "叠加中毒，或用催化提前引爆。";
  uiutil::MakeLeftLabel(pane, style, 18, 404, 378, kText);
  MakePanel(pane, {469, 1}, {638, 347}, kLine);
  DeckList(pane, role, 405, 315, 460);
  // 两个角色共用同一个出发位置。选中的面板可见时，它的按钮才会收取点击。
  auto enter = MakePanelButton(pane, "以" + role.name + "出发", {221, 123}, 274, kPrimary,
      [id = role.id, start] { core::Run::Get().NewGame(id); start(id); });
  if (role.deck.empty() || !start) {
    enter->setEnabled(false);
    uiutil::MakeLeftLabel(pane, "起始牌组为空，请检查卡表", 16, 405, 105, kOrange);
  }
  return pane;
}

Scene* CharacterSelect(const StartSolo& start) {
  using namespace uiutil;
  auto scene = Scene::create();
  Belfry(scene, {480, 320});
  MakePanel(scene, {960, 640}, {480, 320}, {8, 19, 30, 165});
  BackButton(scene, [] { Director::getInstance()->popScene(); });
  uiutil::MakeLeftLabel(scene, "选择角色", 35, 96, 595, kText);
  uiutil::MakeLeftLabel(scene, "沿地图选路，战后选牌或跳过。带着剩余生命和遗物挑战首领。", 17, 48, 544, kMuted);
  std::array<Node*, 2> panes = {{
      CharacterPanel(scene, core::GetCharacter(core::CharacterId::kWarrior), start),
      CharacterPanel(scene, core::GetCharacter(core::CharacterId::kPoisoner), start)}};
  panes[1]->setVisible(false);
  MakeRoleTabs(scene, {803, 591}, 108, core::CharacterId::kWarrior, [panes](core::CharacterId role) {
    const int index = role == core::CharacterId::kWarrior ? 0 : 1;
    if (panes[index]->isVisible()) return;
    panes[1-index]->setVisible(false);
    panes[index]->setVisible(true);
    panes[index]->stopAllActions();
    panes[index]->setPosition(Vec2::ZERO);
    Reveal(panes[index], 9);
  });
  Reveal(panes[0]);
  return scene;
}

// 四个入口共用一份选择状态：悬停预览，点击后记住选择，弹出子页面时恢复选择。
class MenuDock final : public Node {
 public:
  CREATE_FUNC(MenuDock);

  bool init() override {
    if (!Node::init()) return false;
    const Rect dock(48, 49, 864, 86);
    uiutil::Frost(this, dock.size, {dock.getMidX(), dock.getMidY()}, 38, {480, 320}, 960);
    auto mouse = EventListenerMouse::create();
    mouse->onMouseMove = [this, dock](EventMouse* event) {
      const auto point = convertToNodeSpace({event->getCursorX(), event->getCursorY()});
      // 经过胶囊间隙或内边距时保留当前预览，离开整条玻璃栏才恢复上次点击的入口。
      if (!dock.containsPoint(point)) {
        Highlight(chosen_);
        return;
      }
      for (size_t i = 0; i < options_.size(); ++i) {
        const auto button = options_[i];
        if (button->getBoundingBox().containsPoint(point)) {
          Highlight(button->isEnabled() ? i : chosen_);
          return;
        }
      }
    };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(mouse, this);
    return true;
  }

  void AddOption(const std::string& name, const std::function<void()>& open, bool enabled = true) {
    const size_t index = options_.size();
    // 胶囊等宽、间隔 12；控件本身负责光斑、按压回弹和整块点击。
    auto button = uiutil::MakePanelButton(this, name, {168.f + 208.f * index, 92}, 196, kSecondary,
        [this, index, open] {
          chosen_ = index;
          Highlight(index);
          if (open) open();
        });
    options_.push_back(button);
    uiutil::SetPanelButtonSelected(button, index == chosen_);
    button->setEnabled(enabled);
  }

 private:
  std::vector<MenuItemLabel*> options_;
  size_t chosen_ = 0;
  size_t highlighted_ = 0;

  void Highlight(size_t index) {
    if (index == highlighted_) return;
    uiutil::SetPanelButtonSelected(options_[highlighted_], false);
    uiutil::SetPanelButtonSelected(options_[index], true);
    highlighted_ = index;
  }
};
}  // 匿名命名空间

// 单人选角和图鉴叠放在主菜单上，返回时保留入口的选中状态。
cocos2d::Scene* CreateMainMenu(const std::function<void()>& open_cards, const StartSolo& start,
                               const std::function<void()>& open_relics,
                               const std::function<void()>& open_lobby) {
  auto scene = cocos2d::Scene::create();
  uiutil::MakePanel(scene, {960, 640}, {480, 320}, kInk);
  uiutil::Belfry(scene, {480, 320});
  auto shade = LayerGradient::create({9, 20, 32, 0}, {6, 14, 24, 148}, {0, -1});
  scene->addChild(shade);
  auto hero = Node::create();
  scene->addChild(hero);
  // 标题落在钟楼左侧的暗部，副标题与菜单分开排版，避免遮挡右侧铜钟。
  auto title = uiutil::MakeLeftLabel(hero, "雾钟塔", 102, 94, 371, kText);
  title->enableShadow({3, 13, 25, 205}, {2, -5});
  uiutil::MakePanel(hero, {49, 2}, {128, 276}, Color4B(kOrange));
  uiutil::MakeLeftLabel(hero, "卡组构筑  ·  钟楼冒险", 18, 170, 279, kCyan);
  uiutil::Reveal(hero, 16);
  auto dock = MenuDock::create();
  scene->addChild(dock);
  const auto& roles = core::Characters();
  const bool ready = roles.size() == 2 && std::all_of(roles.begin(), roles.end(),
      [](const core::CharacterDef& role) { return !role.deck.empty(); });
  dock->AddOption("开始冒险", [start] {
    Director::getInstance()->pushScene(CharacterSelect(start));
  }, ready && start);
  dock->AddOption("联机大厅", open_lobby, ready && open_lobby);
  dock->AddOption("卡牌图鉴", open_cards, static_cast<bool>(open_cards));
  dock->AddOption("遗物图鉴", open_relics, static_cast<bool>(open_relics));
  if (!ready) uiutil::MakeLeftLabel(scene, "无法读取初始牌组，请检查 cards/cards.json", 16, 60, 155, kOrange);
  uiutil::Reveal(dock, 14);
  return scene;
}
