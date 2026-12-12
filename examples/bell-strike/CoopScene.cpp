#include "CoopScene.h"

#include <array>
#include <memory>
#include <string>

#include "CoopTrial.h"
#include "HandView.h"
#include "framework/GamePalette.h"
#include "framework/RewardScene.h"
#include "framework/SceneUtil.h"
#include "framework/SceneUtilInternal.h"
#include "network/BattleNet.h"
#include "network/LobbyScene.h"
#include "network/NetSession.h"
#include "world/Run.h"

namespace {
using namespace cocos2d;
using namespace palette;
using uiutil::MakeLeftLabel;

void LeaveCoop() {
  net::NetSession::Get().Close();
  core::Run::Get().Reset();
  Director::getInstance()->popScene();
}

std::string Health(const CoopFrame::Seat& player) {
  return player.name + "   " + std::to_string(player.hp) + " / " + std::to_string(player.max_hp);
}

// 单场演练只在房主端创建 CoopTrial。两扇窗口都从同一份 STATE 刷新控件。
class CoopScene final : public Scene {
 public:
  CREATE_FUNC(CoopScene);

  bool init() override {
    if (!Scene::init()) return false;
    DrawTable();
    if (net::NetSession::Get().IsHost()) {
      trial_ = std::make_unique<CoopTrial>();
      if (!trial_->Start(core::Run::Get())) {
        feedback_->setString("未能读取两名玩家的角色，请返回主菜单重新建房。");
        return true;
      }
      net_.SetPlayHandler([this](int seat, int slot) {
        if (trial_->Play(seat, slot)) Publish();
      });
      net_.SetEndHandler([this](int seat) {
        if (trial_->End(seat)) Publish();
      });
      net_.StartHost();
      Publish();
    } else {
      net_.SetStateHandler([this](const std::string& state) { Receive(state); });
      net_.StartClient();
    }
    scheduleUpdate();
    return true;
  }

  void update(float dt) override {
    net_.Poll();
    // 长时间没有收到确认时允许退出。避免自动重发，保证一次点击至多打出一张牌。
    if (pending_ || frame_.max_hp == 0 || frame_.seats[net_.MyPlayerIndex()].ended) {
      waiting_ += dt;
      if (waiting_ >= 12 && waiting_ - dt < 12)
        feedback_->setString("仍在等待对方，请检查连接。左上角可退出本场。");
    }
  }

 private:
  void DrawTable() {
    uiutil::PageGround(this);
    uiutil::BackButton(this, LeaveCoop);
    MakeLeftLabel(this, "双人演练", 34, 95, 596, kText);
    role_ = MakeLeftLabel(this, "", 18, 688, 594, kCyan);
    uiutil::RoundedArt(this, "practice/belfry.jpg", {906, 212}, {480, 440}, 26);
    uiutil::Frost(this, {298, 182}, {193, 440}, 22, {480, 440}, 906);
    for (int i = 0; i < 2; ++i) {
      player_[i] = MakeLeftLabel(this, "", 20, 62, 504 - 86 * i, i ? kText : kCyan);
      detail_[i] = MakeLeftLabel(this, "", 16, 62, 470 - 86 * i, kMuted);
    }
    uiutil::MakePanel(this, {258, 1}, {193, 441}, kLine);
    uiutil::Frost(this, {310, 116}, {760, 407}, 22, {480, 440}, 906);
    enemy_ = MakeLeftLabel(this, "", 21, 625, 438, kText);
    uiutil::MakePanel(this, {268, 5}, {760, 410}, kLine);
    bar_ = uiutil::MakePanel(this, {268, 5}, {760, 410}, Color4B(kOrange));
    intent_ = MakeLeftLabel(this, "", 16, 625, 382, kOrange);
    feedback_ = MakeLeftLabel(this, "等待房主同步手牌…", 17, 32, 298, kText);
    feedback_->setDimensions(688, 50);
    feedback_->setAlignment(TextHAlignment::LEFT, TextVAlignment::CENTER);
    end_ = uiutil::MakePanelButton(this, "结束回合", {839, 296}, 174, kPrimary,
                                   [this] { Submit(-1); });
    end_->setEnabled(false);
    piles_ = MakeLeftLabel(this, "", 17, 32, 249, kCyan);
    hand_ = HandView::create();
    addChild(hand_);
    hand_->Setup([this](int, int slot) { Submit(slot); });
    hand_->setVisible(false);
  }

  // -1 只用来表示点击结束回合。发送后锁定手牌，直到房主确认自己的操作。
  void Submit(int slot) {
    const auto& me = frame_.seats[net_.MyPlayerIndex()];
    if (pending_ || frame_.over || me.ended || !me.hp) return;
    if (slot >= 0 && (slot >= static_cast<int>(me.hand.size()) ||
                      core::GetCard(me.hand[slot]).cost > me.energy)) return;
    if (trial_) {
      const bool changed = slot < 0 ? trial_->End(0) : trial_->Play(0, slot);
      if (changed) Publish();
      return;
    }
    pending_ = slot < 0 ? net_.SendEnd() : net_.SendPlay(slot);
    waiting_ = 0;
    Refresh();
  }

  void Publish() {
    const auto state = trial_->Snapshot();
    net_.BroadcastState(state);
    Receive(state);
    if (frame_.over) net_.BroadcastResult(frame_.won, core::Run::Get().seed());
  }

  void Receive(const std::string& state) {
    if (frame_.over) return;
    const int seat = net_.MyPlayerIndex();
    const auto previous = frame_.seats[seat];
    if (!frame_.Read(state)) {
      feedback_->setString("无法读取战斗数据，请确认两边使用同一版试玩包。");
      return;
    }
    const auto& me = frame_.seats[seat];
    // 同伴也可能恰好出牌。只在自己的手牌、能量或回合发生变化时解除等待。
    if (me.ended || me.hand != previous.hand || me.energy != previous.energy ||
        me.status != previous.status) pending_ = false;
    waiting_ = 0;
    if (frame_.over) {
      unscheduleUpdate();
      Director::getInstance()->replaceScene(uiutil::CreateResultScene(
          frame_.won, frame_.won ? "合力击破镇塔洪钟" : "两名玩家均已倒下",
          Health(frame_.seats[0]) + "       " + Health(frame_.seats[1]), "双人演练 · 单场结算", LeaveCoop));
      return;
    }
    Refresh();
  }

  void Refresh() {
    const int seat = net_.MyPlayerIndex();
    const auto& me = frame_.seats[seat];
    role_->setString(std::string(seat == 0 ? "房主" : "加入者") + "   ·   " + me.status);
    for (int i = 0; i < 2; ++i) {
      const auto& player = frame_.seats[i == 0 ? seat : 1 - seat];
      player_[i]->setString((i == 0 ? "我方   " : "队友   ") + Health(player));
      const auto action = !player.hp ? "已倒下" : (player.ended ? "已结束" : "行动中");
      detail_[i]->setString("护盾 " + std::to_string(player.block) + "     能量 " +
                            std::to_string(player.energy) + "     " + action);
    }
    enemy_->setString(frame_.enemy + "     " + std::to_string(frame_.hp) + " / " +
                      std::to_string(frame_.max_hp));
    bar_->setContentSize({268.f * frame_.hp / frame_.max_hp, 5});
    intent_->setString(frame_.intent + "    " + frame_.status);
    piles_->setString("能量 " + std::to_string(me.energy) + "      抽牌堆 " +
                      std::to_string(me.draw) + "      弃牌堆 " + std::to_string(me.discard));
    std::string lock;
    if (!me.hp) lock = "已倒下";
    else if (me.ended) lock = "等待队友";
    else if (pending_) lock = "正在同步";
    feedback_->setString(lock.empty() ? frame_.message : lock + " · " + frame_.message);
    end_->setEnabled(lock.empty());
    uiutil::SetButtonText(end_, lock.empty() ? "结束回合" : lock);
    hand_->setVisible(true);
    hand_->ShowCoop(me.hand, me.energy, lock);
  }

  net::BattleNet net_;
  std::unique_ptr<CoopTrial> trial_;
  CoopFrame frame_;
  bool pending_ = false;
  float waiting_ = 0;
  std::array<Label*, 2> player_{}, detail_{};
  Label *role_, *enemy_, *intent_, *feedback_, *piles_;
  LayerColor* bar_;
  MenuItemLabel* end_;
  HandView* hand_;
};
}  // 匿名命名空间

void OpenCoopLobby() {
  auto lobby = LobbyScene::createScene();
  auto director = Director::getInstance();
  // 将玻璃装饰画在大厅已有的背景层内，避免 x64 下后添加的整屏节点盖过按钮。
  for (auto child : lobby->getChildren()) {
    if (auto ground = dynamic_cast<LayerColor*>(child)) {
      uiutil::PageGround(ground);
      uiutil::Surface(ground, {552, 412}, {480, 305}, kPanel, 28, true);
      // 角色图和打法提示放在两侧，中央留给大厅分阶段显示的建房、选角、准备按钮。
      for (const auto& role : core::Characters()) {
        const bool warden = role.id == core::CharacterId::kWarrior;
        const float x = warden ? 105.f : 855.f;
        uiutil::RoundedArt(ground, warden ? "practice/warden.jpg" : "practice/herbalist.jpg",
                           {154, 204}, {x, 353}, 22);
        uiutil::MakeTitle(ground, role.name, 24, {x, 222}, kText);
        uiutil::MakeLabel(ground, warden ? "架盾 · 卸甲反击" : "叠毒 · 催化引爆", 16, {x, 184}, kCyan);
      }
      break;
    }
  }
  uiutil::MakeLabel(lobby, "同机可直接加入。局域网请按退格键清空地址，再输入房主的 IPv4 地址。", 16, {480, 62}, kMuted);

  // C 当前将返回和开始都转到临时页。仅接管大厅退出的这一次切换，正式地图接入后可移除此处。
  auto route = EventListenerCustom::create(Director::EVENT_BEFORE_SET_NEXT_SCENE, [lobby](EventCustom*) {
    auto director = Director::getInstance();
    if (director->getRunningScene() != lobby) return;
    if (net::NetSession::Get().Started()) director->replaceScene(CoopScene::create());
    else director->popScene();
  });
  lobby->getEventDispatcher()->addEventListenerWithSceneGraphPriority(route, lobby);
  director->pushScene(lobby);
}
