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

constexpr int kSkip = -1;
constexpr int kPending = -2;

// 跨场景只保存加入者的选择和对应奖励，避免保留已销毁的界面。
struct RewardChoice {
  int index = kPending;
  std::vector<int> deck;
  std::vector<int> offers;
  std::string relic;

  // 下标依赖候选顺序，重连时三项都相同才可重发。
  bool Matches(const std::vector<int>& cards, const std::vector<int>& options,
               const std::string& gift) const {
    return index != kPending && deck == cards && offers == options && relic == gift;
  }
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

void ShowOffers(Node* page, const std::vector<int>& deck, const std::vector<int>& offers,
                const std::function<void(int)>& submit) {
  // 候选牌按原顺序居中，回调返回下标。
  const int count = std::min(3, static_cast<int>(offers.size()));
  constexpr float kSpacing = 284;
  const float first_x = 480 - (count - 1) * kSpacing / 2;
  for (int i = 0; i < count; ++i) {
    const int id = offers[i];
    const bool enabled = core::IsPlayableCard(id);
    std::string note = "仅图鉴";
    if (enabled) {
      const auto copies = std::count(deck.begin(), deck.end(), id);
      note = core::RewardDirectionText(id) + "  ·  牌组已有 " + std::to_string(copies) + " 张";
    }
    const float x = first_x + i * kSpacing;
    auto card = MakeBigCardButton(page, id, {x, 320},
        [submit, i] { submit(i); }, enabled, note);
    Reveal(card, 8.f + 4.f * i);
  }
}

void ShowChoice(Node* parent, const RewardChoice& reward, int index) {
  std::string text = "已跳过选牌";
  if (index != kSkip) text = "已加入「" + core::GetCard(reward.offers[index]).name + "」";
  MakeTitle(parent, text, 32, {480, 362}, kText);
  const auto& gift = core::GetRelic(reward.relic);
  if (!gift.id.empty()) MakeLabel(parent, "所得遗物  ·  " + gift.name, 20, {480, 304}, kCyan);
}
}  // 匿名命名空间

void ClearRewardChoice() {
  confirmed = {};
}

cocos2d::Scene* CreateDeckScene(const std::vector<int>& deck, const std::string& context) {
  auto scene = Scene::create();
  auto page = Page(scene, "本局牌组");
  auto summary = "共 " + std::to_string(deck.size()) + " 张";
  if (!context.empty()) summary += " · " + context;
  MakeLeftLabel(page, summary, 17, 40, 531, kCyan);
  std::map<int, int> counts;
  for (int id : deck) ++counts[id];
  if (counts.empty()) return scene;
  // 牌种多时缩小行距，保证最后一行留在面板内。
  const float row = std::min(65.f, 464.f / counts.size());
  const float height = row * counts.size();
  Surface(page, {880, height}, {480, 498 - height / 2}, kPanel, 24, true);
  float y = 498 - row / 2;
  for (const auto& entry : counts) {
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
  if (guest && choose && confirmed.Matches(deck, offers, relic_id)) {
    PageGround(scene);
    MakeLabel(scene, "正在确认本场奖励", 22, {480, 320}, kText);
    // 等场景切换完成再重发。
    const int index = confirmed.index;
    scene->scheduleOnce([choose, index](float) { choose(index); }, 0, "confirm-choice");
    return scene;
  }
  ClearRewardChoice();
  auto page = Page(scene, "战后选牌", false);
  const RewardChoice reward{kPending, deck, offers, relic_id};
  auto submit = [page, choose, reward, guest](int index) {
    if (!page->isVisible() || !choose) return;
    // 先关闭操作区，再通知流程层，防止等待队友时重复确认。
    page->setVisible(false);
    if (guest) {
      confirmed = reward;
      confirmed.index = index;
    }
    ShowChoice(page->getParent(), reward, index);
    choose(index);
  };
  std::string hint = "没有可选卡牌，点击跳过继续。";
  if (!offers.empty()) {
    hint = "选一张加入牌组，或跳过并保留现有的 " + std::to_string(deck.size()) + " 张牌。";
  }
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
  ShowOffers(page, deck, offers, submit);
  // 遗物单独展示，拿牌和跳过都能获得它。
  Surface(page, {878, 85}, {480, 68}, kPanel, 27, true);
  const auto& relic = core::GetRelic(relic_id);
  if (!relic.id.empty()) {
    RoundedArt(page, "ui/relics/" + relic.id + ".jpg", {63, 63}, {87, 68}, 14);
    MakeLeftLabel(page, "所得遗物   " + relic.name, 20, 134, 85, kCyan);
    MakeLeftLabel(page, relic.desc + "   跳过选牌也会保留。", 16, 134, 52, kText, {574, 34});
  }
  MakePanelButton(page, "跳过选牌", {805, 68}, 174, kSecondary, [submit] { submit(kSkip); });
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
