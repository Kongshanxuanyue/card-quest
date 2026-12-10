#include "GamePalette.h"
#include "MainMenu.h"

#include <algorithm>
#include <map>
#include <array>
#include <string>
#include <vector>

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

// 仅在当前版本没有接入正式大厅时显示；建房、加入房间和网络连接由 C 的大厅处理。
void ShowLobbyNotice() {
  auto scene = Scene::create();
  uiutil::PageGround(scene);
  auto sheet = Node::create();
  scene->addChild(sheet);
  uiutil::Surface(sheet, {544, 256}, {480, 320}, kPanel, 28, true);
  Text(sheet, "联机大厅", 36, 250, 392, kText, true);
  Text(sheet, "当前试玩版尚未开放创建房间和加入房间。", 19, 250, 326, kMuted);
  uiutil::MakePanelButton(sheet, "返回主菜单", {480, 247}, 196, kPrimary,
                          [] { Director::getInstance()->popScene(); });
  uiutil::Reveal(sheet);
  Director::getInstance()->pushScene(scene);
}

// 四个入口共用一份选择状态：悬停临时预览，点击后记住选择，从子页面返回时仍指向该入口。
class MenuDock final : public Node {
 public:
  CREATE_FUNC(MenuDock);

  bool init() override {
    if (!Node::init()) return false;
    uiutil::Frost(this, {864, 86}, {480, 92}, 38, {480, 320}, 960);
    auto mouse = EventListenerMouse::create();
    mouse->onMouseMove = [this](EventMouse* event) {
      const auto point = convertToNodeSpace({event->getCursorX(), event->getCursorY()});
      for (size_t i = 0; i < options_.size(); ++i) {
        const auto button = options_[i];
        if (button->isEnabled() && button->getBoundingBox().containsPoint(point)) {
          Highlight(i);
          return;
        }
      }
      Highlight(chosen_);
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
    const auto size = button->getContentSize();
    button->getLabel()->setPositionY(size.height / 2 + 3);  // 抵消黑体行框留白，让字在胶囊内视觉居中。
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

// “开始冒险”在主菜单上方打开选人页，返回时会露出原菜单。“钟楼练习场”走单独的练习入口。
cocos2d::Scene* CreateMainMenu(const std::function<void()>& open_practice, const StartSolo& start,
                               const std::function<void()>& open_relic_demo,
                               const std::function<void()>& open_lobby) {
  auto scene = cocos2d::Scene::create();
  Backdrop(scene);
  auto shade = LayerGradient::create({9, 20, 32, 12}, {6, 14, 24, 228}, {0, -1});
  scene->addChild(shade);
  auto hero = Node::create();
  scene->addChild(hero);
  Text(hero, "卡组构筑冒险", 20, 60, 299, kCyan);
  Text(hero, "雾钟塔", 82, 52, 230, kText, true);
  uiutil::Reveal(hero, 16);
  auto dock = MenuDock::create();
  scene->addChild(dock);
  dock->AddOption("开始冒险", [start] {
    Director::getInstance()->pushScene(CharacterSelect(start));
  });
  dock->AddOption("联机大厅", open_lobby ? open_lobby : ShowLobbyNotice);
  const auto& roles = core::Characters();
  const bool ready = std::any_of(roles.begin(), roles.end(),
                                 [](const core::CharacterDef& role) { return !role.deck.empty(); });
  dock->AddOption("钟楼练习场", open_practice, ready && open_practice);
  if (open_relic_demo && !core::GetCharacter(core::CharacterId::kPoisoner).deck.empty()) {
    dock->AddOption("雾药师 · 遗物演练", open_relic_demo);
  }
  if (!ready) Text(scene, "请检查卡表 cards/cards.json", 16, 60, 155, kOrange);
  uiutil::Reveal(dock, 14);
  return scene;
}
