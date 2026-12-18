#include "MainMenu.h"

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
using namespace uiutil;

void DeckList(Node* parent, const core::CharacterDef& role, float x, float top, float width) {
  MakeLeftLabel(parent, "初始牌组 · " + std::to_string(role.deck.size()) + " 张", 18, x, top, kCyan);
  // 同名牌合并展示，总数按实际张数算。
  std::map<int, int> copies;
  for (int id : role.deck) ++copies[id];
  int row = 0;
  for (const auto& entry : copies) {
    const float y = top - 35 - 27 * row++;
    RoundedArt(parent, core::CardArtPath(entry.first), {24, 24}, {x + 12, y - 2}, 5);
    MakeLeftLabel(parent, core::GetCard(entry.first).name, 17, x + 35, y, kText);
    auto count = MakeLeftLabel(parent, "× " + std::to_string(entry.second), 17, x + width, y, kMuted);
    count->setAnchorPoint(Vec2::ANCHOR_MIDDLE_RIGHT);
  }
}

Node* CharacterPanel(Scene* scene, const core::CharacterDef& role, const StartSolo& start) {
  const bool warden = role.id == core::CharacterId::kWarrior;
  auto pane = Node::create();
  scene->addChild(pane);
  Frost(pane, {872, 440}, {480, 292}, 30, {480, 320}, 960);
  RoundedArt(pane, warden ? "ui/warden.jpg" : "ui/herbalist.jpg",
             {294, 306}, {221, 327}, 22);
  MakeLeftLabel(pane, role.name, 43, 401, 466, kText);
  MakeLeftLabel(pane, "初始生命  " + std::to_string(role.max_hp), 16, 404, 418, kCyan);
  const auto style = warden ? "用架盾抵挡攻击，用撞钟步攻守兼备。" : "叠加中毒，或用催化提前引爆。";
  MakeLeftLabel(pane, style, 18, 404, 378, kText);
  MakePanel(pane, {469, 1}, {638, 347}, kLine);
  DeckList(pane, role, 405, 315, 460);
  // 仅在点击出发时开局，切换角色只更换预览。
  MakePanelButton(pane, "以" + role.name + "出发", {221, 123}, 274, kPrimary,
      [id = role.id, start] {
        core::Run::Get().NewGame(id);
        start(id);
      });
  return pane;
}

Scene* CharacterSelect(const StartSolo& start) {
  auto scene = Scene::create();
  Belfry(scene, {480, 320});
  MakePanel(scene, {960, 640}, {480, 320}, {8, 19, 30, 165});
  BackButton(scene, [] { Director::getInstance()->popScene(); });
  MakeLeftLabel(scene, "选择角色", 35, 96, 595, kText);
  MakeLeftLabel(scene, "沿地图选路，战后选牌或跳过。带着剩余生命和遗物挑战首领。", 17, 48, 544, kMuted);
  auto warrior = CharacterPanel(scene, core::GetCharacter(core::CharacterId::kWarrior), start);
  auto herbalist = CharacterPanel(scene, core::GetCharacter(core::CharacterId::kPoisoner), start);
  herbalist->setVisible(false);
  Reveal(warrior);
  MakeRoleTabs(scene, {803, 591}, 108, core::CharacterId::kWarrior,
      [warrior, herbalist](core::CharacterId id) {
        const bool is_warrior = id == core::CharacterId::kWarrior;
        auto selected = is_warrior ? warrior : herbalist;
        if (selected->isVisible()) return;
        warrior->setVisible(is_warrior);
        herbalist->setVisible(!is_warrior);
        selected->stopAllActions();
        selected->setPosition(Vec2::ZERO);
        Reveal(selected, 9);
      });
  return scene;
}

// chosen_ 记住点击的入口，highlighted_ 记录当前高亮。
class MenuDock final : public Node {
 public:
  CREATE_FUNC(MenuDock);

  bool init() override {
    if (!Node::init()) return false;
    const Rect dock(48, 49, 864, 86);
    Frost(this, dock.size, {dock.getMidX(), dock.getMidY()}, 38, {480, 320}, 960);
    auto mouse = EventListenerMouse::create();
    mouse->onMouseMove = [this, dock](EventMouse* event) {
      const auto point = convertToNodeSpace({event->getCursorX(), event->getCursorY()});
      // 跨过按钮间隙时保持高亮，离开菜单再恢复点击项。
      if (!dock.containsPoint(point)) {
        Highlight(chosen_);
        return;
      }
      for (auto button : options_) {
        if (!button->getBoundingBox().containsPoint(point)) continue;
        if (button->isEnabled()) Highlight(button);
        else Highlight(chosen_);
        return;
      }
    };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(mouse, this);
    return true;
  }

  void AddOption(const std::string& name, const std::function<void()>& open, bool enabled = true) {
    const float x = 168.f + 208.f * options_.size();
    auto button = MakePanelButton(this, name, {x, 92}, 196, kSecondary, {});
    button->setEnabled(enabled && open);
    button->setCallback([this, button, open](Ref*) {
      chosen_ = button;
      Highlight(button);
      if (open) open();
    });
    options_.push_back(button);
    if (!chosen_) {
      chosen_ = button;
      Highlight(button);
    }
  }

 private:
  std::vector<MenuItemLabel*> options_;
  MenuItemLabel* chosen_ = nullptr;
  MenuItemLabel* highlighted_ = nullptr;

  void Highlight(MenuItemLabel* button) {
    if (button == highlighted_) return;
    if (highlighted_) SetPanelButtonSelected(highlighted_, false);
    SetPanelButtonSelected(button, true);
    highlighted_ = button;
  }
};
}  // 匿名命名空间

// 单人选角和图鉴叠放在主菜单上，返回时保留入口的选中状态。
cocos2d::Scene* CreateMainMenu(const std::function<void()>& open_cards, const StartSolo& start,
                               const std::function<void()>& open_relics,
                               const std::function<void()>& open_lobby) {
  auto scene = Scene::create();
  MakePanel(scene, {960, 640}, {480, 320}, kInk);
  Belfry(scene, {480, 320});
  auto shade = LayerGradient::create({9, 20, 32, 0}, {6, 14, 24, 148}, {0, -1});
  scene->addChild(shade);
  auto hero = Node::create();
  scene->addChild(hero);
  auto title = MakeLeftLabel(hero, "雾钟塔", 102, 94, 371, kText);
  title->enableShadow({3, 13, 25, 205}, {2, -5});
  MakePanel(hero, {49, 2}, {128, 276}, Color4B(kOrange));
  MakeLeftLabel(hero, "卡组构筑  ·  钟楼冒险", 18, 170, 279, kCyan);
  Reveal(hero, 16);
  auto dock = MenuDock::create();
  scene->addChild(dock);
  const auto& roles = core::Characters();
  const bool ready = roles.size() == 2 && !roles[0].deck.empty() && !roles[1].deck.empty();
  dock->AddOption("开始冒险", [start] {
    Director::getInstance()->pushScene(CharacterSelect(start));
  }, ready && start);
  dock->AddOption("联机大厅", open_lobby, ready);
  dock->AddOption("卡牌图鉴", open_cards);
  dock->AddOption("遗物图鉴", open_relics);
  if (!ready) MakeLeftLabel(scene, "无法读取初始牌组，请检查 cards/cards.json", 16, 60, 155, kOrange);
  Reveal(dock, 14);
  return scene;
}
