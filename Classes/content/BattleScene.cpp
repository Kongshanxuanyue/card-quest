#include "BattleScene.h"

#include <algorithm>
#include <iterator>
#include <map>
#include <string>

#include "Battle.h"
#include "BattleInternal.h"
#include "Content.h"
#include "framework/SceneUtil.h"
#include "network/BattleNet.h"
#include "network/NetSession.h"
#include "world/Run.h"
#if __has_include("world/NodeProtocol.h")
#include "world/NodeProtocol.h"
#endif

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
                int maximum, const string& status, Color3B color) {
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
  // 头像占去左侧 102 像素，状态行与实际血条居中对齐。
  auto row = MakeLabel(root, status, 17, {x + 51, 486}, color);
  if (row->getContentSize().width > 292) {
    row->setScale(292 / row->getContentSize().width);
  }
}

class BattleScene : public Scene {
 public:
  CREATE_FUNC(BattleScene);

  bool Start(const std::function<void(bool)>& finish, bool host) {
    Run& run = Run::Get();
    const auto players = run.MakeSetups();
    const MapNode& node = run.CurrentEnemy();
    const string& id = node.enemy_id;
    if (!finish || players.size() != (host ? 2u : 1u) || id.empty()) return false;
#if __has_include("world/NodeProtocol.h")
    // 普通、精英和首领共用战斗入口。商店、事件和休息由地图处理。
    const auto* route = node_protocol::FindRoute(node.type);
    if (!route || route->scene != node_protocol::Scene::kBattle) return false;
    elite_ = node.type == room::kElite;
#endif
    bool alive = false;
    for (const auto& player : players) {
      if (player.deck.empty()) return false;
      if (player.hp > 0) alive = true;
    }
    if (!alive) return false;
    battle_.Setup(players, id, run.seed() + run.floor() * 97);
    battle_.Start();
    if (!battle_.GetEnemy()) {
      return false;
    }
    finish_ = finish;
    floor_ = run.floor();
    floor_count_ = run.floor_count();
    if (host) {
      network_.SetPlayHandler([this](int seat, int index) {
        if (index >= 0) Resolve(seat, index);
      });
      network_.SetEndHandler([this](int seat) { Resolve(seat, -1); });
      network_.StartHost();
      network_.BroadcastState(battle_.Serialize());
      scheduleUpdate();
    }
    DrawBoard();
    return true;
  }

  bool StartClient(const string& snapshot, int floor,
                   const std::function<void(const string&)>& next) {
    if (!next || !battle_.ApplySnapshot(snapshot) || battle_.player_count() != 2) return false;
    floor_ = floor;
    floor_count_ = Run::Get().floor_count();
    next_ = next;
    network_.StartClient();
    DrawBoard();
    scheduleUpdate();
    return true;
  }

 private:
  Battle battle_;
  std::function<void(bool)> finish_;
  net::BattleNet network_;
  std::function<void(const string&)> next_;
  int floor_ = 0;
  int floor_count_ = 0;
  bool elite_ = false;
  bool pending_ = false;
  float wait_ = 0;
  int page_ = 0;
  enum class Pile { kNone, kDraw, kDiscard, kAll };
  Pile pile_ = Pile::kNone;
  int pile_page_ = 0;
  int offset_ = 0;
  bool show_relics_ = false;
  bool refreshing_ = false;
  string error_;
  // [C集成-07] C（刘建韬）：战败/首领层的本地结算兜底计时。
  float over_wait_ = 0;
  bool finished_ = false;

  // 等当前按钮的点击回调结束后再移除旧控件。
  void Refresh() {
    if (refreshing_) return;
    refreshing_ = true;
    scheduleOnce([this](float) {
      removeAllChildren();
      DrawBoard();
      refreshing_ = false;
    }, 0, "refresh_battle");
  }

  void Act(int hand_index) {
    if (refreshing_ || battle_.over() || pending_) return;
    show_relics_ = false;
    offset_ = 0;
    if (network_.MyPlayerIndex() == 1) {
      if (hand_index < 0) network_.SendEnd();
      else network_.SendPlay(hand_index);
      pending_ = true;
      wait_ = 0;
      error_ = "等待主机确认";
      Refresh();
      return;
    }
    Resolve(0, hand_index);
  }

  void Resolve(int seat, int hand_index) {
    if (battle_.over()) return;
    string error;
    const int turn = battle_.turn();
    if (hand_index < 0) {
      battle_.EndTurn(seat, &error);
    } else {
      battle_.PlayCard(seat, hand_index, &error);
    }
    if (seat == 0) error_ = error;
    if (turn != battle_.turn()) page_ = 0;
    if (battle_.over()) {
      Run& run = Run::Get();
      for (int i = 0; i < battle_.player_count(); ++i) {
        run.SetHp(i, battle_.GetPlayer(i)->hp());
      }
      if (battle_.win() && !run.boss_floor()) {
        // 新版 EnsureReward 同时结算铜钱和遗物，四层版需单独生成战利品。
        run.EnsureReward();
        if (run.last_loot().empty()) run.RollLoot();
      }
    }
    if (network_.networked()) network_.BroadcastState(battle_.Serialize());
    Refresh();
  }

  void update(float delta) override {
    if (finished_) return;
    if (network_.mode() == net::BattleNet::Mode::kHost) {
      network_.Poll();
      return;
    }
    if (pending_) {
      wait_ += delta;
      if (wait_ >= 5) {
        error_ = "等待同步，请检查连接";
        pending_ = false;
        Refresh();
      }
    }
    // [C集成-03] C（刘建韬）：使用 C 的 TakeIf，只消费战斗消息，
    // STATE 后面的 REWARD/RESULT 留给当前场景的后续流程。
    string line;
    while (net::NetSession::Get().TakeIf("STATE ", &line)) {
      if (line.find("STATE ") == 0) {
        const int turn = battle_.turn();
        // 长局中日志可能淘汰旧条目，条数相同也可能是队友的新动作。
        const auto previous_log = battle_.log();
        const auto discarded = battle_.GetPlayer(1)->DiscardPileCount();
        const auto drawn = battle_.GetPlayer(1)->DrawPileCount();
        if (!battle_.ApplySnapshot(line.substr(6))) continue;
        if (turn != battle_.turn()) page_ = 0;
        const Player& player = *battle_.GetPlayer(1);
        // 队友也可能刚刚出牌。只收到他的变化时，继续等自己的操作结果。
        const bool acted = turn != battle_.turn() || player.ended() || battle_.over() ||
                           player.DiscardPileCount() != discarded || player.DrawPileCount() != drawn;
        if (!pending_ || acted || previous_log == battle_.log()) {
          error_ = pending_ && !acted ? "操作未生效，请检查出牌条件" : "";
          pending_ = false;
        }
        offset_ = 0;
        Refresh();
      }
    }
    // [C集成-07] C（刘建韬）：REWARD/RESULT 分开消费，先奖励后结算互不吞消息。
    while (net::NetSession::Get().TakeIf("REWARD|", &line)) {
      if (finished_) return;
      finished_ = true;
      next_(line);
      return;
    }
    while (net::NetSession::Get().TakeIf("RESULT|", &line)) {
      if (finished_) return;
      finished_ = true;
      next_(line);
      return;
    }
    // [C集成-07] C（刘建韬）：战败或首领层没有奖励阶段，不能再等主机的 RESULT。
    // 超时后按本地胜负与种子结算，避免客户端永久停在“等待主机继续”。
    if (battle_.over() && (!battle_.win() || Run::Get().boss_floor())) {
      over_wait_ += delta;
      if (over_wait_ >= 3.f) {
        finished_ = true;
        const string result = "RESULT|" + string(battle_.win() ? "1" : "0") + "|" +
                              to_string(Run::Get().last_seed());
        next_(result);
      }
    }
  }

  void DrawHistory(const Player& player) {
    MakePanel(this, {908, 92}, {480, 399}, {14, 30, 48, 255});
    MakeButton(this, show_relics_ ? "看日志" : "看遗物", {118, 400}, [this] {
      if (refreshing_) return;
      show_relics_ = !show_relics_;
      offset_ = 0;
      if (!pending_) error_.clear();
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

  void ShowPile(Pile pile) {
    if (refreshing_ || battle_.over()) return;
    pile_ = pile;
    pile_page_ = 0;
    Refresh();
  }

  // 保持战斗场景运行，查看期间继续处理队友操作与结算消息。
  void DrawPileView(const Player& player) {
    MakePanel(this, {960, 640}, {480, 320}, {12, 24, 41, 255});
    MakeButton(this, "返回战斗", {847, 584}, [this] { ShowPile(Pile::kNone); }, 18);
    if (!player.HasPileDetails()) {
      MakeLabel(this, "主机仅同步了牌堆张数，请使用同一版本联机", 21, {480, 320}, kMuted);
      return;
    }
    string title;
    std::vector<int> cards;
    if (pile_ == Pile::kDraw) {
      title = "抽牌堆";
      cards = player.DrawCards();
    } else if (pile_ == Pile::kDiscard) {
      title = "弃牌堆";
      cards = player.DiscardCards();
    } else {
      title = "完整牌组";
      cards = player.AllCards();
    }
    MakeLabel(this, title + "    " + to_string(cards.size()) + " 张", 28, {156, 584}, kGold);
    if (cards.empty()) {
      MakeLabel(this, title + "为空", 23, {480, 320}, kMuted);
      return;
    }
    const string hint = pile_ == Pile::kDraw ? "按种类展示，抽取顺序隐藏" :
                        pile_ == Pile::kAll ? "包含手牌、抽牌堆和弃牌堆" : "同名卡牌合并展示";
    MakeLabel(this, hint, 18, {480, 583}, kMuted);
    std::map<int, int> totals;
    for (int id : cards) ++totals[id];
    constexpr int kKindsPerPage = 3;
    const int kinds = static_cast<int>(totals.size());
    const int pages = (kinds + kKindsPerPage - 1) / kKindsPerPage;
    pile_page_ = std::min(pile_page_, pages - 1);
    const int first = pile_page_ * kKindsPerPage;
    const int visible = std::min(kKindsPerPage, kinds - first);
    auto entry = totals.begin();
    std::advance(entry, first);
    for (int i = 0; i < visible; ++i, ++entry) {
      const float x = 480 + 266.f * (i - (visible - 1) / 2.f);
      uiutil::MakeBigCardButton(this, entry->first, {x, 330}, {}, true,
                                "共 " + to_string(entry->second) + " 张");
    }
    if (pages <= 1) return;
    MakeButton(this, "上一页", {300, 77}, [this] {
      if (refreshing_) return;
      --pile_page_;
      Refresh();
    }, 18)->setEnabled(pile_page_ > 0);
    MakeLabel(this, to_string(pile_page_ + 1) + " / " + to_string(pages), 18, {480, 77});
    MakeButton(this, "下一页", {660, 77}, [this] {
      if (refreshing_) return;
      ++pile_page_;
      Refresh();
    }, 18)->setEnabled(pile_page_ + 1 < pages);
  }

  void DrawHand(const Player& player) {
    const auto& hand = player.hand();
    const int count = static_cast<int>(hand.size());
    const int pages = (count + kCardsPerPage - 1) / kCardsPerPage;
    page_ = std::min(page_, std::max(0, pages - 1));
    MakeButton(this, pending_ ? "等待确认" : "结束回合", {833, 316},
               [this] { Act(-1); }, 22)->setEnabled(!pending_);
    if (pages > 1) {
      auto paging = Node::create();
      addChild(paging);
      MakeButton(paging, "上一页", {505, 316}, [this] {
        if (refreshing_) return;
        --page_;
        Refresh();
      }, 17)->setEnabled(page_ > 0);
      MakeLabel(this, to_string(page_ + 1) + "/" + to_string(pages), 17, {594, 316});
      MakeButton(paging, "下一页", {680, 316}, [this] {
        if (refreshing_) return;
        ++page_;
        Refresh();
      }, 17)->setEnabled(page_ + 1 < pages);
    }
    if (count == 0 && !pending_) {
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
          [this, index] { Act(index); }, enough && !pending_, enough ? "" : "能量不足");
    }
  }

  void DrawBoard() {
    const int seat = network_.MyPlayerIndex();
    const Player& player = *battle_.GetPlayer(seat);
    const Enemy& enemy = *battle_.GetEnemy();
    if (pile_ != Pile::kNone && !battle_.over()) {
      DrawPileView(player);
      return;
    }
    MakePanel(this, {960, 640}, {480, 320}, {12, 24, 41, 255});
    string progress = "第 " + to_string(floor_ + 1);
    if (floor_count_ > 0) progress += "/" + to_string(floor_count_);
    progress += " 层";
    if (elite_) progress += " · 精英";
    if (floor_ + 1 == floor_count_) progress += " · 首领";
    MakeLabel(this, progress + "    回合 " + to_string(battle_.turn()), 17, {132, 607}, kMuted);
    if (network_.networked() && error_.empty()) {
      const Player& ally = *battle_.GetPlayer(1 - seat);
      const string status = ally.hp() == 0 ? "阵亡" : ally.ended() ? "已结束" : "行动中";
      MakeLabel(this, "队友 " + ally.name() + "   生命 " + to_string(ally.hp()) +
                "   护盾 " + to_string(ally.block()) + "   " + status, 16, {477, 607}, kMint);
    } else {
      MakeLabel(this, error_, 18, {477, 607}, kCoral);
    }
    string hero = "护盾 " + to_string(player.block()) + "    能量 " + to_string(player.energy());
    if (player.strength()) hero += "    力量 " + to_string(player.strength());
    if (player.retaining_block()) hero += "    留盾";
    string foe = "护盾 " + to_string(enemy.block()) + "    中毒 " + to_string(enemy.poison());
    if (enemy.vulnerable()) foe += "    易伤 " + to_string(enemy.vulnerable());
    DrawHealth(this, 249, player.name(), player.hp(), player.max_hp(), hero, kMint);
    DrawHealth(this, 711, enemy.name(), enemy.hp(), enemy.max_hp(), foe, kCoral);
    DrawHistory(player);
    if (!battle_.over()) {
      MakeButton(this, "抽牌堆 " + to_string(player.DrawPileCount()), {89, 316},
                 [this] { ShowPile(Pile::kDraw); }, 17);
      MakeButton(this, "弃牌堆 " + to_string(player.DiscardPileCount()), {237, 316},
                 [this] { ShowPile(Pile::kDiscard); }, 17);
      MakeButton(this, "完整牌组", {385, 316}, [this] { ShowPile(Pile::kAll); }, 17);
      MakeLabel(this, "敌人意图    " + enemy.IntentDisplay(battle_.player_count()),
                20, {812, 607}, kGold);
      if (player.ended() || player.hp() == 0) {
        MakeLabel(this, player.hp() == 0 ? "已阵亡，正在观战" : "等待队友结束回合",
                  22, {480, 180}, kMuted);
      } else {
        DrawHand(player);
      }
      return;
    }
    MakeLabel(this, battle_.win() ? "战斗胜利" : "战斗失败", 36, {480, 224}, kGold);
    if (seat == 1) {
      MakeLabel(this, "等待主机继续", 20, {480, 130}, kMuted);
      return;
    }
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
  return scene && scene->Start(finish, false) ? scene : nullptr;
}

cocos2d::Scene* CreateHostBattleScene(const std::function<void(bool)>& finish) {
  auto scene = BattleScene::create();
  return scene && scene->Start(finish, true) ? scene : nullptr;
}

cocos2d::Scene* CreateClientBattleScene(const std::string& snapshot, int floor,
                                       const std::function<void(const std::string&)>& next) {
  auto scene = BattleScene::create();
  return scene && scene->StartClient(snapshot, floor, next) ? scene : nullptr;
}

}  // namespace core
