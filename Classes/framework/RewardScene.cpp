#include "RewardScene.h"

#include <algorithm>
#include <map>
#include "SceneUtil.h"
#include "SceneUtilInternal.h"
#include "content/Content.h"
#include "content/ContentInternal.h"

namespace uiutil {
namespace {
using namespace cocos2d;
const Color3B kPaper(244, 226, 191), kGold(239, 181, 105), kMuted(205, 205, 184);
const Color4B kInk(29, 36, 36, 255), kPanel(44, 55, 53, 255), kGreen(54, 90, 79, 255);

Label* Line(Node* parent, const std::string& text, int size, float x, float y, Color3B color) {
  auto label = MakeLabel(parent, text, size, {x, y}, color);
  label->setAnchorPoint(Vec2::ANCHOR_MIDDLE_LEFT);
  return label;
}

Scene* Page(const std::string& title) {
  auto scene = Scene::create();
  MakePanel(scene, {960, 640}, {480, 320}, kInk);
  Line(scene, title, 36, 40, 583, kPaper)->setSystemFontName("SimSun");
  return scene;
}
}  // 匿名命名空间

cocos2d::Scene* CreateDeckScene(const std::vector<int>& deck, const std::string& context) {
  auto scene = Page("本局牌组");
  Line(scene, "共 " + std::to_string(deck.size()) + " 张" + (context.empty() ? "" : " · " + context), 17, 40,
       531, kGold);
  MakePanelButton(scene, "返回", {844, 580}, 148, kPanel,
                  [] { Director::getInstance()->popScene(); });
  // 页首统计每张实体牌，列表按编号统计份数。领到已有的“催化”时，总数加一，原来那一行的数量也加一。
  std::map<int, int> counts;
  for (int id : deck) ++counts[id];
  float y = 466;
  for (auto entry : counts) {
    const auto& card = core::GetCard(entry.first);
    MakePanel(scene, {880, 56}, {480, y}, kPanel);
    Line(scene, card.name, 23, 58, y, kPaper);
    Line(scene, std::to_string(card.cost) + " 费", 17, 222, y, kGold);
    auto effect = core::CardEffectText(card);
    std::replace(effect.begin(), effect.end(), '\n', ' ');
    Line(scene, effect, 17, 312, y, kMuted);
    Line(scene, "× " + std::to_string(entry.second), 18, 848, y, kPaper);
    y -= 65;
  }
  return scene;
}

cocos2d::Scene* CreateRewardScene(const std::vector<int>& deck, const std::vector<int>& offers,
                                  const std::string& relic_id,
                                  const std::function<void(int)>& choose) {
  auto scene = Page("战后选牌");
  Line(scene, "点击下方一张卡面，牌组增至 " + std::to_string(deck.size() + 1) +
              " 张。跳过则保留 " + std::to_string(deck.size()) + " 张。", 18, 40, 532, kMuted);
  // 这里按值保存选牌前的牌组。打开查看页再返回，仍能从原来的三张候选牌中选择。
  MakePanelButton(scene, "查看现有牌组", {813, 578}, 214, kPanel, [deck] {
    Director::getInstance()->pushScene(CreateDeckScene(deck, "正在选奖励 · 返回后点击一张卡面即可加入牌组"));
  });
  for (size_t i = 0; i < offers.size() && i < 3; ++i) {
    const int id = offers[i];
    // 卡面显示当前持有几张，点击时把候选位置 i 交回战场。战场用 offers[i] 取得要加入的牌号。
    const auto count = std::count(deck.begin(), deck.end(), id);
    MakeBigCardButton(
        scene, id, {196.0f + i * 284, 320}, [choose, i] { choose(static_cast<int>(i)); }, true,
        "牌组已有 " + std::to_string(count) + " 张");
  }
  // 遗物单独展示，拿牌和跳过都能获得它。
  const auto& relic = core::GetRelic(relic_id);
  if (!relic.id.empty()) {
    Line(scene, "所得遗物   " + relic.name, 22, 42, 92, kGold);
    Line(scene, relic.desc + "   跳过选牌也会保留。", 17, 42, 52, kPaper);
  }
  MakePanelButton(scene, "跳过选牌", {815, 74}, 206, kGreen, [choose] { choose(-1); });
  return scene;
}

cocos2d::Scene* CreateResultScene(bool won, const std::string& outcome, const std::string& details,
                                  const std::string& choice, const std::function<void()>& leave) {
  auto scene = Page(won ? "胜利" : "落败");
  MakePanel(scene, {880, 314}, {480, 322}, kPanel);
  Line(scene, outcome, 34, 76, 411, kPaper)->setSystemFontName("SimSun");
  Line(scene, details, 22, 76, 326, kGold);
  Line(scene, choice, 19, 76, 246, kMuted);
  MakePanelButton(scene, "返回主菜单", {774, 88}, 248, kGreen, leave);
  return scene;
}
}  // uiutil 命名空间
