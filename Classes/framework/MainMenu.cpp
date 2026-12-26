#include "MainMenu.h"

#include <cmath>
#include <map>
#include <string>
#include <vector>

#include "GamePalette.h"
#include "SceneUtil.h"
#include "SceneUtilInternal.h"
#include "content/Content.h"
#include "content/ContentInternal.h"
#include "network/NetSession.h"
#include "ui/UIEditBox/UIEditBox.h"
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
  const auto style = warden ? "起手用架盾防守，再收集留盾、易伤和连击牌。"
                            : "滴毒叠层，催化耗毒追击。萃毒针可返还能量。";
  MakeLeftLabel(pane, style, 18, 404, 378, kText, {470, 34});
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
  MakeLeftLabel(scene, "右上角切换角色。默认冒险共十五层，在地图切换到八层快速模式会重新开局。", 17, 48, 544, kMuted);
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

void StyleLobbyItem(MenuItemLabel* item) {
  auto label = dynamic_cast<Label*>(item->getLabel());
  if (!label) return;
  // 搜索时房间名为空，按标签预留的尺寸设置点击范围。
  if (item->getContentSize().width == 0) item->setContentSize(label->getDimensions());

  // 连接中断时停用准备和开始按钮。是否已准备由大厅判断。
  if (label->getString() != "开始章节" && label->getString() != "准备") return;
  item->setCascadeOpacityEnabled(true);
  item->schedule([item](float) {
    if (!item->isVisible()) return;
    const bool online = net::NetSession::Get().State() == net::NetSession::LinkState::kConnected;
    if (online == item->isEnabled()) return;
    item->setEnabled(online);
    item->setOpacity(online ? 255 : 114);
  }, "lobby-connection");
}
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

void DecorateLobby(cocos2d::Scene* scene) {
  // 只处理大厅根节点的控件，房间列表和连接逻辑仍由大厅管理。
  LayerColor* background = nullptr;
  for (auto child : scene->getChildren()) {
    if (auto layer = dynamic_cast<LayerColor*>(child)) background = layer;
  }
  if (!background || background->getChildByName("lobby-panel")) return;
  MenuItemLabel* back = nullptr;
  MenuItemLabel* diagnostics = nullptr;
  for (auto child : scene->getChildren()) {
    if (auto box = dynamic_cast<ui::EditBox*>(child)) {
      box->setFontColor(Color3B(29, 47, 65));
      box->setPlaceholderFontColor(Color3B(78, 99, 119));
    }
    if (auto label = dynamic_cast<Label*>(child)) {
      if (label->getPositionY() >= 515 || std::abs(label->getPositionX() - 480) >= 10) continue;
      label->enableWrap(false);
      label->setDimensions(524, 28);
      label->setAlignment(TextHAlignment::CENTER, TextVAlignment::CENTER);
      label->setOverflow(Label::Overflow::SHRINK);
    }
    if (auto menu = dynamic_cast<Menu*>(child)) {
      for (auto node : menu->getChildren()) {
        auto item = dynamic_cast<MenuItemLabel*>(node);
        if (!item) continue;
        StyleLobbyItem(item);
        if (!item->getChildByName("panel")) continue;  // 跳过房间列表
        const auto text = item->getString();
        if (text == "返回主菜单") back = item;
        if (text == "导出诊断") diagnostics = item;
      }
    }
  }
  // 与创建、加入两列对齐。旧版大厅只有返回按钮时仍保持居中。
  if (back && diagnostics) {
    back->setPositionX(405);
    diagnostics->setPositionX(555);
  }
  PageGround(background);
  // 中间留给 C 的房间列表和两个原生输入框。
  Surface(background, {572, 432}, {480, 308}, kPanel, 26, true)->setName("lobby-panel");
  MakeLabel(background, "同机双开用 127.0.0.1。两台电脑联机请填房主的局域网 IPv4 地址。",
            16, {480, 70}, kMuted);
  for (const auto& role : core::Characters()) {
    const bool warrior = role.id == core::CharacterId::kWarrior;
    const float x = warrior ? 99.f : 861.f;
    RoundedArt(background, warrior ? "ui/warden.jpg" : "ui/herbalist.jpg",
               {154, 188}, {x, 351}, 21, true);
    MakeTitle(background, role.name, 23, {x, 224}, kText);
    MakeLabel(background, warrior ? "留盾 · 易伤 · 连击" : "叠毒 · 催化 · 回能", 16, {x, 190}, kCyan);
  }
}
