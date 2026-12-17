#include "RewardScene.h"

#include <algorithm>
#include <map>

#include "GamePalette.h"
#include "SceneUtil.h"
#include "SceneUtilInternal.h"
#include "content/Content.h"
#include "content/ContentInternal.h"
#include "network/NetSession.h"
#include "world/Run.h"

namespace uiutil {
namespace {
using namespace cocos2d;
using namespace palette;

// 只保存加入者已确认的内容，不保存场景、按钮或网络回调。-1 为跳过，-2 为未选择。
struct RewardChoice {
  int index = -2;
  std::vector<int> deck, offers;
  std::string relic;
};
RewardChoice confirmed;

Node* Page(Scene* scene, const std::string& title, bool back = true) {
  PageGround(scene);
  auto page = Node::create();
  scene->addChild(page);
  if (back) BackButton(page, [] { Director::getInstance()->popScene(); });
  MakeLeftLabel(page, title, 36, back ? 96.f : 44.f, 595, kText);
  Reveal(page);
  return page;
}
}  // 匿名命名空间

void ClearRewardChoice() {
  confirmed = {};
}

cocos2d::Scene* CreateDeckScene(const std::vector<int>& deck, const std::string& context) {
  auto scene = Scene::create();
  auto page = Page(scene, "本局牌组");
  MakeLeftLabel(page, "共 " + std::to_string(deck.size()) + " 张" + (context.empty() ? "" : " · " + context), 17, 40,
       531, kCyan);
  // 页首统计总张数，列表合并同名牌。
  std::map<int, int> counts;
  for (int id : deck) ++counts[id];
  // 按实际牌种数分配行高，保留下边距。
  const float row = std::min(65.f, 464.f / std::max<size_t>(1, counts.size()));
  if (!counts.empty()) {
    const float height = row * counts.size();
    Surface(page, {880, height}, {480, 498-height/2}, kPanel, 24, true);
  }
  float y = 498 - row / 2;
  for (auto entry : counts) {
    const auto& card = core::GetCard(entry.first);
    if (y < 498 - row) MakePanel(page, {822, 1}, {480, y + row / 2}, kLine);
    RoundedArt(page, core::CardArtPath(card.id), {40, 40}, {89, y}, 9);
    MakeTitle(page, card.name, 21, {125, y}, kText)->setAnchorPoint(Vec2::ANCHOR_MIDDLE_LEFT);
    MakeLeftLabel(page, std::to_string(card.cost) + " 费", 17, 241, y, kCyan);
    MakeLeftLabel(page, core::CardEffectText(card), 17, 312, y, kMuted, {515, row - 4});
    MakeLeftLabel(page, "× " + std::to_string(entry.second), 18, 848, y, kText);
    y -= row;
  }
  return scene;
}

cocos2d::Scene* CreateRewardScene(const std::vector<int>& deck, const std::vector<int>& offers,
                                  const std::string& relic_id,
                                  const std::function<void(int)>& choose,
                                  const std::string& encounter_hint) {
  auto scene = Scene::create();
  const auto& session = net::NetSession::Get();
  const bool guest = session.Started() && !session.IsHost();
  // 重连可能再次收到同一份奖励。候选顺序也要相同，才能复用原下标。
  if (guest && choose && confirmed.index != -2 && confirmed.offers == offers &&
      confirmed.deck == deck && confirmed.relic == relic_id) {
    PageGround(scene);
    MakeLabel(scene, "正在确认本场奖励", 22, {480, 320}, kText);
    // 先让场景入栈，再通过流程层提供的回调确认，避免切页时重入。
    scene->scheduleOnce([choose, index = confirmed.index](float) { choose(index); }, 0, "confirm-choice");
    return scene;
  }
  ClearRewardChoice();
  auto page = Page(scene, "战后选牌", false);
  // 选择下标对应原始候选顺序。提交后隐藏操作区，防止等待同伴时重复确认。
  auto submit = [page, choose, deck, offers, relic_id, guest](int index) {
    if (!page->isVisible() || !choose) return;
    page->setVisible(false);
    if (guest) confirmed = {index, deck, offers, relic_id};
    auto parent = page->getParent();
    const auto choice = index < 0 ? "已跳过选牌" : "已加入「" + core::GetCard(offers[index]).name + "」";
    MakeTitle(parent, choice, 32, {480, 362}, kText);
    const auto& gift = core::GetRelic(relic_id);
    if (!gift.id.empty()) MakeLabel(parent, "所得遗物  ·  " + gift.name, 20, {480, 304}, kCyan);
    choose(index);
  };
  const auto count = std::min<size_t>(3, offers.size());
  const auto hint = count ? "选一张加入牌组，或跳过并保留现有的 " + std::to_string(deck.size()) + " 张牌。"
                          : "没有可选卡牌，点击跳过继续。";
  MakeLeftLabel(page, hint, 18, 40, 537, kMuted);
  if (!encounter_hint.empty()) MakeLeftLabel(page, encounter_hint, 17, 40, 510, kCyan);
  if (!session.Started()) {
    MakePanelButton(page, "退出本局", {614, 578}, 130, kSecondary, [] {
      core::Run::Get().Reset();
      Director::getInstance()->popScene();
    });
  }
  MakePanelButton(page, "查看现有牌组", {813, 578}, 214, kPanel, [deck] {
    Director::getInstance()->pushScene(CreateDeckScene(deck, "正在选奖励 · 返回后点击一张卡面即可加入牌组"));
  });
  // 角色卡池大小不同，按实际数量居中。下标始终对应收到的候选数组。
  for (size_t i = 0; i < count; ++i) {
    const int id = offers[i];
    const auto copies = std::count(deck.begin(), deck.end(), id);
    const bool enabled = core::IsPlayableCard(id);
    const auto note = enabled ? core::RewardDirectionText(id) + "  ·  牌组已有 " +
                                std::to_string(copies) + " 张" : "仅图鉴";
    const float x = 480.f + (i - (count - 1) * .5f) * 284;
    auto card = MakeBigCardButton(page, id, {x, 320},
        [submit, i] { submit(static_cast<int>(i)); }, enabled, note);
    Reveal(card, 8.f + 4.f * i);
  }
  // 遗物单独展示，拿牌和跳过都能获得它。
  Surface(page, {878, 85}, {480, 68}, kPanel, 27, true);
  const auto& relic = core::GetRelic(relic_id);
  if (!relic.id.empty()) {
    RoundedArt(page, "ui/relics/" + relic.id + ".jpg", {63, 63}, {87, 68}, 14);
    MakeLeftLabel(page, "所得遗物   " + relic.name, 20, 134, 85, kCyan);
    MakeLeftLabel(page, relic.desc + "   跳过选牌也会保留。", 16, 134, 52, kText, {574, 34});
  }
  MakePanelButton(page, "跳过选牌", {805, 68}, 174, kSecondary, [submit] { submit(-1); });
  return scene;
}

cocos2d::Scene* CreateResultScene(bool won, const std::string& outcome, const std::string& details,
                                  const std::string& choice, const std::function<void()>& leave) {
  auto scene = Scene::create();
  PageGround(scene);
  ClearRewardChoice();
  auto body = Node::create();
  scene->addChild(body);
  Surface(body, {776, 432}, {480, 320}, kPanel, 32, true);
  RoundedArt(body, won ? "ui/crest.jpg" : "ui/bell.jpg", {124, 124}, {757, 423}, 24);
  MakeLeftLabel(body, won ? "胜利" : "落败", 62, 152, 454, kText);
  MakeLeftLabel(body, outcome, 26, 156, 379, kText, {512, 58});
  MakePanel(body, {642, 1}, {480, 337}, kLine);
  MakeLeftLabel(body, details, 22, 156, 290, kCyan, {644, 46});
  if (!choice.empty()) MakeLeftLabel(body, choice, 18, 156, 241, kMuted);
  MakePanelButton(body, "返回主菜单", {480, 165}, 226, kPrimary, leave);
  Reveal(body, 16);
  return scene;
}
}  // uiutil 命名空间
