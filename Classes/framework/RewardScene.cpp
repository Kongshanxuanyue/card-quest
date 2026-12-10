#include "GamePalette.h"
#include "RewardScene.h"

#include <algorithm>
#include <array>
#include <map>
#include "SceneUtil.h"
#include "SceneUtilInternal.h"
#include "content/Content.h"
#include "content/ContentInternal.h"

namespace uiutil {
namespace {
using namespace cocos2d;
using namespace palette;

Label* Line(Node* parent, const std::string& text, int size, float x, float y, Color3B color) {
  auto label = MakeLabel(parent, text, size, {x, y}, color);
  label->setAnchorPoint(Vec2::ANCHOR_MIDDLE_LEFT);
  return label;
}

Node* Page(Scene* scene, const std::string& title, bool back = true) {
  PageGround(scene);
  auto page = Node::create();
  scene->addChild(page);
  if (back) BackButton(page, [] { Director::getInstance()->popScene(); });
  Line(page, title, 36, back ? 96.f : 44.f, 595, kText);
  Reveal(page);
  return page;
}
}  // 匿名命名空间

cocos2d::Scene* CreateRelicScene(const std::vector<std::string>& relics,
                                 const std::vector<std::string>& history) {
  auto scene = Scene::create();
  auto page = Page(scene, "遗物记录");
  Line(page, "已装备", 21, 40, 519, kCyan);
  Line(page, "触发与结算顺序", 21, 386, 519, kCyan);
  float y = 446;
  for (const auto& id : relics) {
    const auto& relic = core::GetRelic(id);
    Surface(page, {303, 88}, {191, y}, kPanel, 18, true);
    Line(page, relic.name, 23, 55, y + 18, kText);
    Line(page, relic.desc, 16, 55, y - 18, kMuted);
    y -= 104;
  }
  // 每页按发生顺序阅读，打开时定位到最新一页；翻页只读取进入此页时的快照。
  std::array<Label*, 7> lines;
  for (size_t i = 0; i < lines.size(); ++i) {
    auto line = Line(page, "", 17, 386, 458 - i * 54, kText);
    line->setDimensions(532, 50);
    line->setAlignment(TextHAlignment::LEFT, TextVAlignment::CENTER);
    lines[i] = line;
  }
  const int count = static_cast<int>(history.size()), capacity = static_cast<int>(lines.size());
  const int pages = std::max(1, (count + capacity - 1) / capacity);
  auto counter = Line(page, "", 16, 386, 72, kMuted);
  auto show = [history, lines, count, capacity, pages, counter](int page) {
    counter->setString("第 " + std::to_string(page + 1) + " / " + std::to_string(pages) + " 页");
    const int end = count - (pages - 1 - page) * capacity;
    const int first = std::max(0, end - capacity);
    for (int i = 0; i < capacity; ++i) {
      const int index = first + i;
      lines[i]->setString(index < end ? history[index] : "");
    }
  };
  show(pages - 1);
  if (pages > 1) MakePanelButton(page, "翻页", {844, 72}, 148, kPanel,
      [show, pages, page = pages - 1]() mutable { page = (page + 1) % pages; show(page); });
  return scene;
}

cocos2d::Scene* CreateDeckScene(const std::vector<int>& deck, const std::string& context) {
  auto scene = Scene::create();
  auto page = Page(scene, "本局牌组");
  Line(page, "共 " + std::to_string(deck.size()) + " 张" + (context.empty() ? "" : " · " + context), 17, 40,
       531, kCyan);
  // 页首统计每张实体牌，列表按编号统计份数。领到已有的“催化”时，总数加一，原来那一行的数量也加一。
  std::map<int, int> counts;
  for (int id : deck) ++counts[id];
  if (!counts.empty()) {
    const float height = 65.f * counts.size();
    Surface(page, {880, height}, {480, 498-height/2}, kPanel, 24, true);
  }
  float y = 466;
  for (auto entry : counts) {
    const auto& card = core::GetCard(entry.first);
    if (y < 466) MakePanel(page, {822, 1}, {480, y + 32}, kLine);
    RoundedArt(page, core::CardArtPath(card.id), {40, 40}, {89, y}, 9);
    MakeTitle(page, card.name, 21, {125, y}, kText)->setAnchorPoint(Vec2::ANCHOR_MIDDLE_LEFT);
    Line(page, std::to_string(card.cost) + " 费", 17, 241, y, kCyan);
    auto effect = core::CardEffectText(card);
    std::replace(effect.begin(), effect.end(), '\n', ' ');
    Line(page, effect, 17, 312, y, kMuted);
    Line(page, "× " + std::to_string(entry.second), 18, 848, y, kText);
    y -= 65;
  }
  return scene;
}

cocos2d::Scene* CreateRewardScene(const std::vector<int>& deck, const std::vector<int>& offers,
                                  const std::string& relic_id,
                                  const std::function<void(int)>& choose,
                                  const std::string& encounter_hint) {
  auto scene = Scene::create();
  auto page = Page(scene, "战后选牌", false);
  Line(page, "点击下方一张卡面，牌组增至 " + std::to_string(deck.size() + 1) +
              " 张。跳过则保留 " + std::to_string(deck.size()) + " 张。", 18, 40, 537, kMuted);
  if (!encounter_hint.empty()) Line(page, encounter_hint, 17, 40, 510, kCyan);
  // 这里按值保存选牌前的牌组。打开查看页再返回，仍能从原来的三张候选牌中选择。
  MakePanelButton(page, "查看现有牌组", {813, 578}, 214, kPanel, [deck] {
    Director::getInstance()->pushScene(CreateDeckScene(deck, "正在选奖励 · 返回后点击一张卡面即可加入牌组"));
  });
  for (size_t i = 0; i < offers.size() && i < 3; ++i) {
    const int id = offers[i];
    // 卡面显示当前持有几张，点击时把候选位置 i 交回战场。战场用 offers[i] 取得要加入的牌号。
    const auto count = std::count(deck.begin(), deck.end(), id);
    const auto direction = encounter_hint.empty() ? std::string{} : core::RewardDirectionText(id) + "  ·  ";
    auto card = MakeBigCardButton(
        page, id, {196.0f + i * 284, 320}, [choose, i] { choose(static_cast<int>(i)); }, true,
        direction + "牌组已有 " + std::to_string(count) + " 张");
    Reveal(card, 8.f + 4.f * i);
  }
  // 遗物单独展示，拿牌和跳过都能获得它。
  Surface(page, {878, 85}, {480, 68}, kPanel, 27, true);
  const auto& relic = core::GetRelic(relic_id);
  if (!relic.id.empty()) {
    Line(page, "所得遗物   " + relic.name, 20, 67, 83, kCyan);
    Line(page, relic.desc + "   跳过选牌也会保留。", 16, 67, 52, kText);
  }
  MakePanelButton(page, "跳过选牌", {805, 68}, 174, kSecondary, [choose] { choose(-1); });
  return scene;
}

cocos2d::Scene* CreateResultScene(bool won, const std::string& outcome, const std::string& details,
                                  const std::string& choice, const std::function<void()>& leave) {
  auto scene = Scene::create();
  PageGround(scene);
  auto body = Node::create();
  scene->addChild(body);
  Surface(body, {776, 432}, {480, 320}, kPanel, 32, true);
  Line(body, won ? "胜利" : "落败", 62, 152, 454, kText);
  Line(body, outcome, 26, 156, 379, kText);
  MakePanel(body, {642, 1}, {480, 337}, kLine);
  Line(body, details, 22, 156, 290, kCyan);
  Line(body, choice, 18, 156, 241, kMuted);
  MakePanelButton(body, "返回主菜单", {480, 165}, 226, kPrimary, leave);
  Reveal(body, 16);
  return scene;
}
}  // uiutil 命名空间
