#include "MainMenu.h"

#include <algorithm>
#include <map>
#include <string>

#include "SceneUtil.h"
#include "SceneUtilInternal.h"
#include "content/Content.h"
#include "world/Run.h"

namespace {
using namespace cocos2d;
const Color3B kPaper(243, 225, 191), kMuted(208, 202, 179), kGold(239, 181, 105);
const Color4B kInk(29, 36, 36, 255), kPanel(42, 52, 50, 255);
const Color4B kRed(133, 57, 38, 255), kGreen(54, 90, 79, 255);

Label* Text(Node* parent, const std::string& text, int size, float x, float y,
            Color3B color = kPaper, bool title = false) {
  auto label = uiutil::MakeLabel(parent, text, size, {x, y}, color);
  if (title) label->setSystemFontName("SimSun");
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
  Text(parent, "初始牌组 · " + std::to_string(role.deck.size()) + " 张", 18, x, top, kGold);
  // 总张数取自原始牌组。这里按编号合并重复项，让玩家可以逐行比较两位角色的起始牌。
  std::map<int, int> copies;
  for (int id : role.deck) ++copies[id];
  int row = 0;
  for (const auto& entry : copies) {
    const float y = top - 38 - 32 * row++;
    Text(parent, core::GetCard(entry.first).name, 18, x, y);
    auto count = Text(parent, "× " + std::to_string(entry.second), 17, x + width, y, kMuted);
    count->setAnchorPoint(Vec2::ANCHOR_MIDDLE_RIGHT);
  }
}

void CharacterPanel(Scene* scene, const core::CharacterDef& role, float x, const StartSolo& start) {
  const bool warden = role.id == core::CharacterId::kWarrior;
  // x 是角色栏的左边界。头像、说明和按钮都相对它摆放，左右两栏就能共用这套排版。
  const float left = x + 24;
  uiutil::MakePanel(scene, {426, 444}, {x + 213, 294}, kPanel);
  auto art = Sprite::create(warden ? "cards/1.jpg" : "cards/9.jpg");
  if (art) {
    const auto size = art->getContentSize();
    const float edge = std::min(size.width, size.height);
    art->setTextureRect({(size.width - edge) / 2, (size.height - edge) / 2, edge, edge});
    art->setScale(82 / edge);
    art->setPosition(left + 41, 452);
    scene->addChild(art);
  }
  Text(scene, role.name, 34, left + 101, 471, kPaper, true);
  Text(scene, "初始生命   " + std::to_string(role.max_hp), 17, left + 102, 432, kMuted);
  Text(scene,
       warden ? "用护盾挡下回击，用力量强化连击。" : "叠加中毒持续削弱敌人，也可用催化引爆。", 17,
       left, 378, kPaper);
  uiutil::MakePanel(scene, {378, 1}, {x + 213, 349}, {95, 102, 88, 255});
  DeckList(scene, role, left, 318, 378);
  // 卡表缺失或该角色未配置起始牌时，留在选人页并给出可定位的原因。
  if (role.deck.empty()) {
    Text(scene, "起始牌组为空，请检查 cards/cards.json", 17, left, 252, kGold);
    uiutil::MakePanelButton(scene, "暂时无法出发", {x + 213, 122}, 378, kInk, {})->setEnabled(false);
    return;
  }
  const auto id = role.id;
  uiutil::MakePanelButton(scene, "以" + role.name + "出发", {x + 213, 122}, 378,
                          warden ? kRed : kGreen, [id, start] {
                            // 先让 B 模块建立本局状态和种子，再进入该角色的试炼。
                            core::Run::Get().NewGame(id);
                            start(id);
                          });
}

Scene* CharacterSelect(const StartSolo& start) {
  auto scene = Scene::create();
  uiutil::MakePanel(scene, {960, 640}, {480, 320}, kInk);
  Text(scene, "选择角色", 39, 40, 571, kPaper, true);
  Text(scene, "两战构筑试炼 · 首战后选牌，带着剩余生命挑战洪钟。", 16, 42, 534, kMuted);
  uiutil::MakePanelButton(scene, "返回主菜单", {837, 568}, 162, kPanel,
                          [] { Director::getInstance()->popScene(); });
  const auto& roles = core::Characters();
  for (size_t i = 0; i < roles.size(); ++i) {
    CharacterPanel(scene, roles[i], 40.0f + i * 454.0f, start);
  }
  return scene;
}
}  // 匿名命名空间

// “开始冒险”在主菜单上方打开选人页，返回时会露出原菜单。“钟楼练习场”走单独的练习入口。
cocos2d::Scene* CreateMainMenu(const std::function<void()>& open_practice, const StartSolo& start,
                               const std::function<void()>& open_relic_demo) {
  auto scene = cocos2d::Scene::create();
  Backdrop(scene);
  uiutil::MakePanel(scene, {350, 428}, {217, 272}, {27, 34, 34, 246});
  Text(scene, "雾钟塔", 64, 65, 407, kPaper, true);
  Text(scene, "单人卡组冒险", 20, 70, 342, kGold);
  uiutil::MakePanelButton(scene, "开始冒险", {217, 254}, 294, kRed, [start] {
    cocos2d::Director::getInstance()->pushScene(CharacterSelect(start));
  });
  const auto& roles = core::Characters();
  const bool ready = std::any_of(roles.begin(), roles.end(),
                                 [](const core::CharacterDef& role) { return !role.deck.empty(); });
  uiutil::MakePanelButton(scene, "钟楼练习场", {217, 185}, 294, ready ? kGreen : kInk,
                          open_practice)->setEnabled(ready);
  if (open_relic_demo && !core::GetCharacter(core::CharacterId::kPoisoner).deck.empty())
    uiutil::MakePanelButton(scene, "雾药师 · 遗物演练", {217, 116}, 294, kPanel, open_relic_demo);
  if (!ready) Text(scene, "请检查卡表 cards/cards.json", 16, 71, 111, kGold);
  return scene;
}
