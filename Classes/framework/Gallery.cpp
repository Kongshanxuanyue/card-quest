#include "Gallery.h"

#include <string>

#include "GamePalette.h"
#include "SceneUtil.h"
#include "SceneUtilInternal.h"
#include "content/Content.h"
#include "content/ContentInternal.h"

namespace uiutil {
namespace {
using namespace cocos2d;
using namespace palette;

Scene* Gallery(const std::string& title) {
  auto scene = Scene::create();
  PageGround(scene);
  BackButton(scene, [] { Director::getInstance()->popScene(); });
  MakeLeftLabel(scene, title, 35, 96, 595, kText);
  return scene;
}

void SelectCard(Menu* options, MenuItemLabel* selected, Node* preview, int id) {
  for (auto node : options->getChildren()) {
    SetPanelButtonSelected(static_cast<MenuItemLabel*>(node), node == selected);
  }
  preview->removeAllChildren();
  MakeBigCardButton(preview, id, {744, 299}, {}, true, core::CardSourceText(id));
  Reveal(preview, 7);
}

void ShowCards(Node* page, core::CharacterId role) {
  page->removeAllChildren();
  const auto ids = core::CharacterCardIds(role);
  if (ids.empty()) {
    MakeLabel(page, "未找到角色卡牌", 20, {480, 320}, kText);
    return;
  }
  auto preview = Node::create();
  page->addChild(preview);
  auto options = Menu::create();
  options->setPosition(Vec2::ZERO);
  page->addChild(options);
  for (size_t i = 0; i < ids.size(); ++i) {
    const int id = ids[i];
    // 每列五张，点击只更新右侧预览。
    const float x = i < 5 ? 164.f : 423.f;
    const float y = 458.f - 84.f * (i % 5);
    auto button = MakePanelButton(options, core::GetCard(id).name, {x, y}, 236, kSecondary, {});
    RoundedArt(button, core::CardArtPath(id), {38, 38}, {27, 24}, 18);
    button->setCallback([options, button, preview, id](Ref*) {
      SelectCard(options, button, preview, id);
    });
    if (i == 0) SelectCard(options, button, preview, id);
  }
  MakeLeftLabel(page, "共 " + std::to_string(ids.size()) + " 种    ·    点选牌名查看效果与获取方式", 17, 46, 57, kMuted);
}
}  // 匿名命名空间

Scene* CreateCardGallery() {
  auto scene = Gallery("卡牌图鉴");
  MakeLeftLabel(scene, "井中月可复制牌组中的初始牌。战后奖励牌也可在雾市和旧书摊购买。", 17, 46, 536, kMuted);
  auto page = Node::create();
  scene->addChild(page);
  const auto role = core::CharacterId::kWarrior;
  MakeRoleTabs(scene, {803, 591}, 108, role, [page](core::CharacterId id) { ShowCards(page, id); });
  ShowCards(page, role);
  return scene;
}

Scene* CreateRelicGallery() {
  auto scene = Gallery("遗物图鉴");
  MakeLeftLabel(scene, "精英战和雾市提供本角色尚未持有的遗物。集齐后，精英战额外奖励 40 铜钱。", 17, 46, 536, kMuted);
  const auto& relics = core::Relics();
  for (size_t i = 0; i < relics.size(); ++i) {
    const auto& relic = relics[i];
    std::string owner = "通用";
    if (relic.owner != core::kRelicUniversal) {
      owner = core::CharacterName(static_cast<core::CharacterId>(relic.owner)) + "专属";
    }
    const float x = i % 2 ? 491.f : 42.f;
    const float y = 451.f - 116.f * (i / 2);
    Surface(scene, {427, 103}, {x + 213.5f, y}, kPanel, 18, true);
    RoundedArt(scene, "ui/relics/" + relic.id + ".jpg", {76, 76}, {x + 52, y}, 14);
    MakeLeftLabel(scene, relic.name, 24, x + 105, y + 23, kText);
    auto label = MakeLabel(scene, owner, 16, {x + 408, y + 22}, kCyan);
    label->setAnchorPoint(Vec2::ANCHOR_MIDDLE_RIGHT);
    MakeLeftLabel(scene, relic.desc, 16, x + 105, y - 14, kMuted, {306, 46});
  }
  MakeLeftLabel(scene, "回合结束时，腕绳先加盾，撑钟架再检查护盾，最后由露盏回血。", 16, 46, 28, kMuted);
  return scene;
}
}  // uiutil 命名空间
