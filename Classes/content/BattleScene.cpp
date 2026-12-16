#include "BattleScene.h"

#include <algorithm>
#include <string>

#include "Battle.h"
#include "BattleInternal.h"
#include "Content.h"
#include "framework/SceneUtil.h"
#include "world/Run.h"

namespace core {
namespace {
using namespace cocos2d;
using std::string;
using std::to_string;
using uiutil::MakeButton;
using uiutil::MakeLabel;
using uiutil::MakePanel;

constexpr int kCardsPerPage = 5;
const Color3B kMint(103, 235, 202);
const Color3B kGold(255, 202, 117);
const Color3B kMuted(171, 196, 216);
const Color3B kCoral(255, 151, 126);

void DrawHealth(Node* root, float x, const string& name, int hp,
                int maximum, int block, Color3B color) {
  MakePanel(root, {446, 116}, {x, 516}, {25, 46, 68, 255});
  MakeLabel(root, name, 25, {x - 197, 544}, color)
      ->setAnchorPoint(Vec2::ANCHOR_MIDDLE_LEFT);
  MakeLabel(root, "生命  " + to_string(hp) + " / " + to_string(maximum),
            19, {x + 197, 544})->setAnchorPoint(Vec2::ANCHOR_MIDDLE_RIGHT);
  MakePanel(root, {394, 8}, {x, 515}, {9, 23, 37, 255});
  if (hp > 0 && maximum > 0) {
    const float width = 394.f * std::min(hp, maximum) / maximum;
    MakePanel(root, {width, 8}, {x - 197 + width / 2, 515}, Color4B(color));
  }
  MakeLabel(root, "护盾  " + to_string(block), 18, {x - 197, 486}, kMuted)
      ->setAnchorPoint(Vec2::ANCHOR_MIDDLE_LEFT);
}

class BattleScene : public Scene {
 public:
  CREATE_FUNC(BattleScene);

  bool Start(const std::function<void(bool)>& finish) {
    Run& run = Run::Get();
    const auto players = run.MakeSetups();
    const string& id = run.CurrentEnemy().enemy_id;
    if (!finish || players.size() != 1 || players[0].hp <= 0 ||
        players[0].deck.empty() || id.empty()) {
      return false;
    }
    battle_.Setup(players, id, run.seed() + run.floor() * 97);
    battle_.Start();
    if (!battle_.GetEnemy()) {
      return false;
    }
    finish_ = finish;
    DrawBoard();
    return true;
  }

 private:
  Battle battle_;
  std::function<void(bool)> finish_;
  int turn_ = 1;
  int page_ = 0;
  int offset_ = 0;
  bool show_relics_ = false;
  bool refreshing_ = false;
  string error_;

  // 等当前按钮的点击回调结束后再移除旧控件。
  void Refresh() {
    refreshing_ = true;
    scheduleOnce([this](float) {
      removeAllChildren();
      DrawBoard();
      refreshing_ = false;
    }, 0, "refresh_battle");
  }

  void Act(int hand_index) {
    if (refreshing_ || battle_.over()) {
      return;
    }
    show_relics_ = false;
    offset_ = 0;
    if (hand_index < 0) {
      if (battle_.EndTurn(0, &error_) && !battle_.over()) {
        ++turn_;
        page_ = 0;
      }
    } else {
      battle_.PlayCard(0, hand_index, &error_);
    }
    if (battle_.over()) {
      Run& run = Run::Get();
      run.SetHp(0, battle_.GetPlayer(0)->hp());
      if (battle_.win() && !run.boss_floor()) {
        run.RollReward();
        run.RollLoot();
      }
    }
    Refresh();
  }

  void DrawHistory(const Player& player) {
    MakePanel(this, {908, 92}, {480, 399}, {14, 30, 48, 255});
    MakeButton(this, show_relics_ ? "看日志" : "看遗物", {118, 400}, [this] {
      if (refreshing_) return;
      show_relics_ = !show_relics_;
      offset_ = 0;
      error_.clear();
      Refresh();
    }, 18);

    const auto& log = battle_.log();
    const auto& relics = player.relics();
    const int count = static_cast<int>(show_relics_ ? relics.size() : log.size());
    const int lines = show_relics_ ? 1 : 3;
    if (show_relics_) {
      if (count == 0) {
        MakeLabel(this, "暂无遗物", 18, {480, 400}, kMuted);
      } else {
        const auto& relic = GetRelic(relics[offset_]);
        MakeLabel(this, relic.name + "   " + to_string(offset_ + 1) + "/" +
                  to_string(count), 19, {480, 420}, kGold);
        auto desc = MakeLabel(this, relic.desc, 16, {480, 384});
        desc->setDimensions(512, 48);
        desc->setAlignment(TextHAlignment::CENTER, TextVAlignment::CENTER);
      }
    } else {
      const int first = std::max(0, count - lines - offset_);
      for (int i = first; i < count - offset_; ++i) {
        auto label = MakeLabel(this, log[i], 16, {220, 425.f - 26 * (i - first)},
                               i == count - 1 ? kGold : kMuted);
        label->setAnchorPoint(Vec2::ANCHOR_MIDDLE_LEFT);
        if (label->getContentSize().width > 516) {
          label->setScale(516 / label->getContentSize().width);
        }
      }
    }
    if (count > lines) {
      auto controls = Node::create();
      addChild(controls);
      MakeButton(controls, show_relics_ ? "上一件" : "较早", {827, 422}, [this] {
        if (refreshing_) return;
        offset_ += show_relics_ ? -1 : 1;
        Refresh();
      }, 16)->setEnabled(show_relics_ ? offset_ > 0 : offset_ + lines < count);
      MakeButton(controls, show_relics_ ? "下一件" : "较新", {827, 376}, [this] {
        if (refreshing_) return;
        offset_ += show_relics_ ? 1 : -1;
        Refresh();
      }, 16)->setEnabled(show_relics_ ? offset_ + 1 < count : offset_ > 0);
    }
  }

  void DrawHand(const Player& player) {
    const auto& hand = player.hand();
    const int count = static_cast<int>(hand.size());
    const int pages = (count + kCardsPerPage - 1) / kCardsPerPage;
    page_ = std::min(page_, std::max(0, pages - 1));
    MakeLabel(this, "抽牌堆  " + to_string(player.DrawPileCount()) +
              "     弃牌堆  " + to_string(player.DiscardPileCount()), 17, {132, 316}, kMuted);
    MakeButton(this, "结束回合", {833, 316}, [this] { Act(-1); }, 22);
    if (pages > 1) {
      MakeButton(this, "上一页", {326, 316}, [this] {
        if (refreshing_) return;
        --page_;
        Refresh();
      }, 17)->setEnabled(page_ > 0);
      MakeLabel(this, to_string(page_ + 1) + " / " + to_string(pages), 18, {480, 316});
      MakeButton(this, "下一页", {634, 316}, [this] {
        if (refreshing_) return;
        ++page_;
        Refresh();
      }, 17)->setEnabled(page_ + 1 < pages);
    }
    if (count == 0) {
      MakeLabel(this, "手牌已用完，请结束回合", 21, {480, 148}, kMuted);
    }
    const int first = page_ * kCardsPerPage;
    const int visible = std::min(kCardsPerPage, count - first);
    // 卡牌按钮的按压动画会重置自身缩放，因此统一缩放外层节点。
    auto cards = Node::create();
    cards->setPosition(480, 148);
    cards->setScale(0.77f);
    addChild(cards);
    for (int i = 0; i < visible; ++i) {
      const int index = first + i;
      const int id = hand[index];
      const float x = (i - (visible - 1) / 2.f) * 239;
      const bool enough = GetCard(id).cost <= player.energy();
      uiutil::MakeBigCardButton(cards, id, {x, 0},
          [this, index] { Act(index); }, enough, enough ? "" : "能量不足");
    }
  }

  void DrawBoard() {
    const Player& player = *battle_.GetPlayer(0);
    const Enemy& enemy = *battle_.GetEnemy();
    MakePanel(this, {960, 640}, {480, 320}, {12, 24, 41, 255});
    MakeLabel(this, "第 " + to_string(Run::Get().floor() + 1) + " 层     回合 " +
              to_string(turn_), 20, {124, 607}, kMuted);
    MakeLabel(this, error_, 18, {477, 607}, kCoral);
    DrawHealth(this, 249, player.name(), player.hp(), player.max_hp(), player.block(), kMint);
    DrawHealth(this, 711, enemy.name(), enemy.hp(), enemy.max_hp(), enemy.block(), kCoral);
    MakeLabel(this, "能量  " + to_string(player.energy()), 20, {402, 486}, kGold);
    MakeLabel(this, "中毒  " + to_string(enemy.poison()), 18, {683, 486}, kMint);
    DrawHistory(player);
    if (!battle_.over()) {
      MakeLabel(this, "敌人意图    " + enemy.IntentText(), 20, {812, 607}, kGold);
      DrawHand(player);
      return;
    }
    MakeLabel(this, battle_.win() ? "战斗胜利" : "战斗失败", 36, {480, 224}, kGold);
    MakeButton(this, battle_.win() && !Run::Get().boss_floor() ? "领取奖励" : "查看结算",
               {480, 130}, [this] {
      if (refreshing_) return;
      refreshing_ = true;
      finish_(battle_.win());
    }, 22);
  }
};
}  // namespace

cocos2d::Scene* CreateBattleScene(const std::function<void(bool)>& finish) {
  auto scene = BattleScene::create();
  return scene && scene->Start(finish) ? scene : nullptr;
}

}  // namespace core
