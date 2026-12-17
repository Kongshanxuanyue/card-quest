#include "Gallery.h"

#include <algorithm>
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
  MakeLeftLabel(scene, "标有「仅图鉴」的内容不会进入冒险。", 17, 46, 536, kMuted);
  return scene;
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
  auto options = Node::create();
  page->addChild(options);
  const auto& deck = core::GetCharacter(role).deck;
  const auto rewards = core::RewardCardIds(role);
  for (size_t i = 0; i < ids.size(); ++i) {
    const int id = ids[i];
    const auto copies = std::count(deck.begin(), deck.end(), id);
    const bool reward = std::find(rewards.begin(), rewards.end(), id) != rewards.end();
    std::string source = copies ? "初始 × " + std::to_string(copies) : "";
    if (reward) source += copies ? "  ·  奖励" : "战后奖励";
    if (source.empty()) source = "仅图鉴";

    // 两列各占五行，选中时只更换右侧的展示卡，不绑定出牌操作。
    const float x = i < 5 ? 164.f : 423.f;
    const float y = 458.f - 84.f * (i % 5);
    auto button = MakePanelButton(options, core::GetCard(id).name, {x, y}, 236, kSecondary, {});
    RoundedArt(button, core::CardArtPath(id), {38, 38}, {27, 24}, 18);
    auto select = [options, button, preview, source, id] {
      for (auto menu : options->getChildren()) {
        for (auto node : menu->getChildren()) {
          if (auto item = dynamic_cast<MenuItemLabel*>(node)) SetPanelButtonSelected(item, item == button);
        }
      }
      preview->removeAllChildren();
      MakeBigCardButton(preview, id, {744, 299}, {}, true, source);
      Reveal(preview, 7);
    };
    button->setCallback([select](Ref*) { select(); });
    if (i == 0) select();
  }
  MakeLeftLabel(page, "共 " + std::to_string(ids.size()) + " 种    ·    点选牌名查看效果与获取方式", 17, 46, 57, kMuted);
}
}  // 匿名命名空间

Scene* CreateCardGallery() {
  auto scene = Gallery("卡牌图鉴");
  auto page = Node::create();
  scene->addChild(page);
  const auto role = core::CharacterId::kWarrior;
  MakeRoleTabs(scene, {803, 591}, 108, role, [page](core::CharacterId id) { ShowCards(page, id); });
  ShowCards(page, role);
  return scene;
}

Scene* CreateRelicGallery() {
  auto scene = Gallery("遗物图鉴");
  const auto& relics = core::AllRelics();
  const auto& drops = core::Relics();
  for (size_t i = 0; i < relics.size(); ++i) {
    const auto& relic = relics[i];
    const bool active = std::any_of(drops.begin(), drops.end(),
        [&relic](const core::RelicDef& drop) { return drop.id == relic.id; });
    const auto owner = relic.owner == core::kRelicUniversal ? "通用" :
        core::CharacterName(static_cast<core::CharacterId>(relic.owner)) + "专属";
    const float x = i % 2 ? 491.f : 42.f;
    const float y = 451.f - 116.f * (i / 2);
    Surface(scene, {427, 103}, {x + 213.5f, y}, kPanel, 18, true);
    RoundedArt(scene, "ui/relics/" + relic.id + ".jpg", {76, 76}, {x + 52, y}, 14);
    MakeLeftLabel(scene, relic.name, 24, x + 105, y + 23, kText);
    auto label = MakeLabel(scene, active ? owner : "仅图鉴", 16, {x + 408, y + 22}, active ? kCyan : kMuted);
    label->setAnchorPoint(Vec2::ANCHOR_MIDDLE_RIGHT);
    MakeLeftLabel(scene, relic.desc, 16, x + 105, y - 14, kMuted, {306, 46});
  }
  return scene;
}
}  // uiutil 命名空间
