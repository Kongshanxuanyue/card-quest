#include "framework/GamePalette.h"
#include <algorithm>
#include <cstdlib>
#include <string>
#include <vector>

#include "CardBook.h"
#include "HandView.h"
#include "content/ContentInternal.h"
#include "framework/MainMenu.h"
#include "framework/RewardScene.h"
#include "framework/SceneUtil.h"
#include "framework/SceneUtilInternal.h"
#include "world/Run.h"
#ifdef _WIN32
#include "platform/win32/CCUtils-win32.h"
#endif

namespace {
using namespace cocos2d;
using core::CharacterId;
using namespace palette;
const Vec2 kWorldCenter(480, 426);

Label* Left(Node* node, const std::string& value, int size, float x, float y,
            const Color3B& color) {
  auto label = uiutil::MakeLabel(node, value, size, {x, y}, color);
  label->setAnchorPoint(Vec2::ANCHOR_MIDDLE_LEFT);
  return label;
}

void SetButtonText(MenuItemLabel* button, const std::string& text) {
  auto label = static_cast<Label*>(button->getLabel());
  label->setString(text);
  label->setAnchorPoint(Vec2::ANCHOR_MIDDLE);
  label->setPosition(button->getContentSize() / 2);
}

// 这个场景接收点击、切换页面和刷新画面。一次出牌或结束回合的数值变化交给 CardTrial 计算。
class PracticeScene final : public Scene {
 public:
  CREATE_FUNC(PracticeScene);

  bool init() override {
    if (!Scene::init()) return false;
    // 把战场控件放在同一个父节点下。打开牌册时隐藏这一层，返回后可以接着操作原来的战场。
    field_ = Node::create();
    addChild(field_);
    // 背景节点始终存在。缺图时仍可显示战场、播放受击动作。
    world_ = Node::create();
    world_->setPosition(kWorldCenter);
    field_->addChild(world_);
    uiutil::MakePanel(world_, {990, 900}, Vec2::ZERO, kInk);
    if (FileUtils::getInstance()->isFileExist("practice/belfry.jpg")) {
      if (auto art = Sprite::create("practice/belfry.jpg")) {
        const auto size = art->getContentSize();
        art->setScale(1.02f * std::max(960 / size.width, 640 / size.height));
        world_->addChild(art);
      }
    }

    // 返回始终在左侧；右侧保留牌册入口，低频的角色切换和重练收入更多菜单。
    auto shade = LayerGradient::create({9, 19, 31, 204}, {9, 19, 31, 0}, {0, -1});
    shade->setContentSize({960, 104});
    shade->setPositionY(536);
    field_->addChild(shade);
    uiutil::BackButton(field_, [this] {
      if (round_) core::Run::Get().Reset();
      Director::getInstance()->popScene();
    });
    heading_ = Left(field_, "钟楼练习场", 30, 96, 595, kText);

    more_ = uiutil::MakePanelButton(field_, "", {902, 595}, 60, kSecondary, [this] { OpenTools(); });
    auto dots = DrawNode::create();
    for (float x : {21.f, 30.f, 39.f}) dots->drawDot({x, 24}, 2.f, Color4F::WHITE);
    more_->addChild(dots, 3);
    book_button_ = uiutil::MakePanelButton(field_, "牌册与规则", {780, 595}, 154, kSecondary, [this] {
          if (relic_demo_)
            Director::getInstance()->pushScene(uiutil::CreateDeckScene(deck_, "雾药师遗物演练"));
          else if (round_)
            Director::getInstance()->pushScene(uiutil::CreateDeckScene(
                deck_, round_ == 1 ? "第一战 · 初始牌组，胜利后可领取一张奖励牌" : "第二战 · " + choice_));
          else
            OpenBook();
        });

    // 中部左侧显示玩家，右侧显示铜钟耐久和行动意图。先建好控件，每次出牌只刷新数值。
    uiutil::Frost(field_, {310, 163}, {179, 466}, 23, kWorldCenter, 979.2f);
    turn_ = Left(field_, "", 25, 42, 518, kText);
    player_ = Left(field_, "", 21, 42, 475, kText);
    power_ = Left(field_, "", 17, 42, 434, kMuted);
    goal_ = Left(field_, "目标：击破铜钟", 15, 42, 403, kCyan);
    relic_strip_ = Node::create();
    field_->addChild(relic_strip_);
    uiutil::Frost(relic_strip_, {564, 44}, {630, 533}, 22, kWorldCenter, 979.2f);
    equipment_ = Left(relic_strip_, "", 17, 360, 533, kCyan);
    uiutil::MakeButton(relic_strip_, "查看记录", {854, 533}, [this] {
      const auto& trial = Current();
      Director::getInstance()->pushScene(uiutil::CreateRelicScene(trial.relics, trial.history));
    }, 17);
    uiutil::Frost(field_, {330, 74}, {748, 367}, 18, kWorldCenter, 979.2f);
    target_ = Left(field_, "", 20, 604, 383, kText);
    uiutil::MakePanel(field_, {286, 4}, {747, 364}, kLine);
    health_bar_ = uiutil::MakePanel(field_, {286, 4}, {747, 364}, Color4B(kOrange));
    intent_ = Left(field_, "", 15, 604, 346, kText);
    impact_ = uiutil::MakeLabel(field_, "", 32, {695, 451}, kText);
    impact_->enableOutline(kInk, 2);

    // 下半区像一张从底部升起的操作面板，手牌与结束回合都落在这一层。
    uiutil::Surface(field_, {972, 372}, {480, 140}, kInk, 30, true);
    feedback_ = Left(field_, "", 17, 26, 294, kText);
    feedback_->setDimensions(704, 52);
    feedback_->setAlignment(TextHAlignment::LEFT, TextVAlignment::CENTER);
    // 同一个按钮随战斗状态变换用途。战斗中结束回合，战斗结束后转入领奖或结算。
    end_ = uiutil::MakePanelButton(field_, "结束回合", {853, 295}, 153, kPrimary, [this] {
      auto& trial = Current();
      if (trial.Finished()) {
        if (relic_demo_) StartRelicDemo();
        else FinishEncounter();
        return;
      }
      const int old_hp = trial.player_hp;
      trial.EndTurn();
      Refresh();
      if (trial.player_hp < old_hp)
        Float("生命 −" + std::to_string(old_hp - trial.player_hp), {450, 444});
    });
    uiutil::MakePanel(field_, {894, 1}, {480, 264}, kLine);
    hand_info_ = Left(field_, "", 18, 26, 251, kCyan);
    piles_ = Left(field_, "", 15, 595, 251, kMuted);
    hand_ = HandView::create();
    field_->addChild(hand_);
    hand_->Setup([this](int id, int slot) { Play(session_.active, id, slot); });
    Refresh();
    return true;
  }

  // 选人后从这里开始构筑试炼。复制角色的起始牌组到 deck_，首战奖励只改本局这份副本。
  void StartBuild(CharacterId id) {
    session_.active = id;
    round_ = 1;
    seed_ = core::Run::Get().seed();
    const auto role = core::TrialCharacter(id);
    deck_ = role.deck;
    Current().BeginEncounter({id, role.name, role.max_hp, role.max_hp, deck_, role.relics}, false, seed_);
    more_->setVisible(false);
    book_button_->setPositionX(851);
    SetButtonText(book_button_, "本局牌组");
    heading_->setString("构筑试炼 · 初鸣");
    Refresh();
  }

  // 独立演练使用雾药师真实起始牌组和固定种子，重练时可复现同一顺序，也不会改动冒险存档。
  void StartRelicDemo() {
    const auto player = RelicDemoPlayer();
    relic_demo_ = true;
    session_.active = player.id;
    deck_ = player.deck;
    Current().BeginEncounter(player, false, 1789);
    Current().message += "试着打出「滴毒」，再结束回合。";
    heading_->setString("雾药师 · 遗物演练");
    SetButtonText(book_button_, "本场牌组");
    StopImpact();
    Refresh();
  }

 private:
  CardTrial& Current() { return session_.For(session_.active); }

  void OpenTools() {
    // 菜单打开后，点外侧只关闭菜单。这一次点击不会穿过去出牌或结束回合。
    auto cover = LayerColor::create({7, 15, 25, 62}, 960, 640);
    addChild(cover, 8);
    auto outside = EventListenerTouchOneByOne::create();
    outside->setSwallowTouches(true);
    outside->onTouchBegan = [](Touch*, Event*) { return true; };
    outside->onTouchEnded = [cover](Touch*, Event*) { cover->removeFromParent(); };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(outside, cover);
    auto menu = Node::create();
    cover->addChild(menu);
    const float h = relic_demo_ ? 70.f : 178.f;
    uiutil::Surface(menu, {220, h}, {818, 561-h/2}, {29, 43, 56, 253}, 21, true);
    if (!relic_demo_) {
      for (auto id : {CharacterId::kWarrior, CharacterId::kPoisoner}) {
        auto name = core::CharacterName(id);
        if (id == session_.active) name += "   ✓";
        uiutil::MakePanelButton(menu, name, {818, id == CharacterId::kWarrior ? 529.f : 478.f},
            192, id == session_.active ? kSecondary : kPanel, [this, cover, id] {
          SwitchRole(id);
          cover->removeFromParent();
        });
      }
    }
    uiutil::MakePanelButton(menu, "重新演练", {818, relic_demo_ ? 526.f : 420.f}, 192, kPanel, [this, cover] {
      if (relic_demo_) StartRelicDemo();
      else { Current().Reset(session_.active); StopImpact(); Refresh(); }
      cover->removeFromParent();
    });
    uiutil::Reveal(menu, -8);
  }

  void FinishEncounter() {
    // 自由练习没有战后奖励。切换页面前先标记 leaving_，避免连点两次打开两个奖励页或结算页。
    if (!round_ || leaving_) return;
    leaving_ = true;
    auto* director = Director::getInstance();
    auto& trial = Current();
    // 调用时战斗已经结束。落败或打完第二战就展示最终结果，只有首战胜利才继续挑牌。
    if (trial.player_hp == 0 || round_ == 2) {
      const auto stats = core::CharacterName(session_.active) + "     生命 " +
                         std::to_string(trial.player_hp) + " / " +
                         std::to_string(trial.player_max) + "     牌组 " +
                         std::to_string(deck_.size()) + " 张";
      director->replaceScene(uiutil::CreateResultScene(
          trial.target_hp == 0,
          trial.target_hp == 0 ? "两座铜钟均已击破"
                               : (round_ == 1 ? "止步初鸣试炼" : "止步镇塔洪钟"),
          stats, choice_, [] {
            core::Run::Get().Reset();
            Director::getInstance()->popScene();
          }));
      return;
    }
    // 从当前角色的奖励池洗出至多三张。洗牌使用本局种子，回调保存这组候选，保证点到的就是看到的牌。
    const auto offers = core::TrialRewardOffers(session_.active, seed_ + 1);
    const std::string relic =
        session_.active == CharacterId::kWarrior ? "bronze_clasp" : "herb_pouch";
    // 选牌时同时看到剩余生命和下一战前三回合，与真正开战使用同一份敌人配置。
    std::string outlook = "生命 " + std::to_string(trial.player_hp) + " / " + std::to_string(trial.player_max) +
                          "     镇塔洪钟前三回合  ";
    for (const auto& intent : TrialBell(true).pattern) {
      outlook += intent.value ? " 攻击 " + std::to_string(intent.value) : " 蓄势";
      outlook += "  ";
    }
    director->pushScene(
        uiutil::CreateRewardScene(deck_, offers, relic, [this, offers, relic](int pick) {
          if (round_ != 1) return;
          choice_ = "首战跳过选牌";
          // pick 是三张候选中的位置。有效选择会把牌号追加到 deck_，使 10 张变成 11 张。跳过时传入 -1。
          if (pick >= 0 && static_cast<size_t>(pick) < offers.size()) {
            deck_.push_back(offers[pick]);
            choice_ = "首战收入「" + core::GetCard(offers[pick]).name + "」";
          }
          const auto& gift = core::GetRelic(relic);
          choice_ += "  ·  遗物「" + gift.name + "」";
          round_ = 2;
          leaving_ = false;
          auto& next = Current();
          // 用选牌后的整副牌、首战剩余生命和所得遗物开启第二战。抽牌堆和手牌会重新生成。
          auto equipped = next.relics;
          equipped.push_back(relic);
          next.BeginEncounter({session_.active, core::CharacterName(session_.active), next.player_hp,
                               next.player_max, deck_, equipped}, true, seed_ + 2);
          next.message = choice_ + "。" + next.message;
          heading_->setString("构筑试炼 · 洪钟");
          StopImpact();
          Refresh();
          Director::getInstance()->popScene();
        }, outlook));
  }

  // 首次打开时把牌册连接到当前演练和出牌函数，以后复用同一层，让玩家返回后接着打。
  void OpenBook() {
    if (!book_) {
      book_ = CardBook::create();
      book_->Setup(
          session_, [this] { CloseBook(); }, [this](CharacterId role, int id) { Play(role, id); });
      addChild(book_, 1);
    }
    hand_->ClearHover();
    field_->setVisible(false);
    book_->Open();
    book_->stopAllActions();
    book_->setPosition(Vec2::ZERO);
    uiutil::Reveal(book_, 14);
  }

  void CloseBook() {
    if (book_) book_->setVisible(false);
    field_->setVisible(true);
  }

  void SwitchRole(CharacterId role) {
    if (session_.active == role) return;
    StopImpact();
    session_.active = role;
    Refresh();
  }

  // 切角色或进入下一战前把背景和飘字复位，避免上一击的震动和提示带到新画面。
  void StopImpact() {
    world_->stopAllActions();
    world_->setPosition(kWorldCenter);
    impact_->stopAllActions();
    impact_->setOpacity(0);
  }

  void Float(const std::string& text, const Vec2& origin) {
    impact_->stopAllActions();
    impact_->setString(text);
    impact_->setPosition(origin);
    impact_->setOpacity(255);
    impact_->runAction(Spawn::create(
        MoveBy::create(.55f, {0, uiutil::MotionEnabled() ? 24.f : 0.f}),
        Sequence::create(DelayTime::create(.23f), FadeOut::create(.32f), nullptr), nullptr));
  }

  void Play(CharacterId role, int id, int slot = -1) {
    auto& trial = session_.For(role);
    // 先记下出牌前的耐久和护盾。成功结算后比较前后差值，用实际变化播放飘字和受击动画。
    const int old_hp = trial.target_hp, old_block = trial.block, old_poison = trial.poison;
    if (!trial.Play(id, slot)) {
      Refresh();
      return;
    }
    if (field_->isVisible()) hand_->PlayFeedback(id, slot);
    session_.active = role;
    CloseBook();
    StopImpact();
    Refresh();
    const auto& card = core::GetCard(id);
    if (trial.target_hp < old_hp) {
      Float("−" + std::to_string(old_hp - trial.target_hp), {676, 446});
      if (uiutil::MotionEnabled()) world_->runAction(Sequence::create(MoveBy::create(.05f, {4, 0}),
                                         MoveTo::create(.14f, kWorldCenter), nullptr));
    } else if (trial.block > old_block)
      Float("护盾 +" + std::to_string(trial.block - old_block), {450, 444});
    else if (trial.poison > old_poison)
      Float("中毒 +" + std::to_string(trial.poison - old_poison), {666, 446});
    else if (card.strength)
      Float("力量 +" + std::to_string(card.strength), {180, 451});
  }

  // 把当前角色的战斗状态写回标签、血条和按钮。构筑试炼逐张展示手牌，自由练习按牌种显示在手份数。
  void Refresh() {
    auto& trial = Current();
    relic_strip_->setVisible(!trial.relics.empty());
    if (!trial.relics.empty()) {
      std::string names = "已装备";
      for (const auto& id : trial.relics) names += "   " + core::GetRelic(id).name;
      equipment_->setString(names);
    }
    turn_->setString(core::CharacterName(session_.active) + "   第 " + std::to_string(trial.turn) +
                     " 回合");
    player_->setString("生命  " + std::to_string(trial.player_hp) + " / " +
                       std::to_string(trial.player_max));
    power_->setString("护盾  " + std::to_string(trial.block) + "      力量  " +
                      std::to_string(trial.strength) + (trial.retain ? "      留盾" : ""));
    target_->setString(std::string(round_ == 2 ? "镇塔洪钟   " : "铜钟耐久   ") +
                       std::to_string(trial.target_hp) + " / " + std::to_string(trial.target_max));
    health_bar_->setContentSize({286.0f * trial.target_hp / trial.target_max, 4});
    const auto intent = trial.Incoming()
                            ? "攻击 " + std::to_string(trial.Incoming()) + " 点"
                            : "蓄势 · 下回合重击 " + std::to_string(trial.NextIncoming());
    std::string status = "     中毒 " + std::to_string(trial.poison) + " 层";
    if (trial.vulnerable) status += "  易伤 " + std::to_string(trial.vulnerable) + " 层";
    intent_->setString(trial.Finished()
                           ? (trial.target_hp == 0 ? "胜利 · 铜钟已击破" : "落败 · 生命耗尽")
                           : "意图 · " + intent + status);
    if (round_ || relic_demo_) {
      goal_->setString(trial.Finished() ? (trial.target_hp ? "生命耗尽" : "铜钟已击破")
                                        : "现在结束回合，预计损失 " +
                                              std::to_string(trial.ProjectedLoss()) + " 生命");
      SetButtonText(end_, !trial.Finished()
                              ? "结束回合"
                              : (relic_demo_ ? "再练一次" :
                                 (trial.target_hp == 0 && round_ == 1 ? "领取战利品" : "查看结算")));
    }
    feedback_->setString(trial.message);
    end_->setEnabled(round_ || relic_demo_ || !trial.Finished());
    hand_info_->setString("能量  " + std::to_string(trial.energy) + "       手牌  " +
                          std::to_string(trial.hand.size()));
    piles_->setString("抽牌堆  " + std::to_string(trial.draw_pile.size()) + "     弃牌堆  " +
                      std::to_string(trial.discard.size()));
    hand_->Show(trial, session_.active, round_ != 0 || relic_demo_);
  }

  TrialSession session_;
  int round_ = 0;  // 0 表示自由练习，1 和 2 分别表示构筑试炼的第一战和第二战。
  unsigned seed_ = 0;
  bool leaving_ = false;
  bool relic_demo_ = false;
  std::vector<int> deck_;
  std::string choice_ = "首战尚未取得战利品";
  Node* field_ = nullptr;
  CardBook* book_ = nullptr;
  Node* world_ = nullptr;
  Node* relic_strip_ = nullptr;
  Label* equipment_ = nullptr;
  HandView* hand_ = nullptr;
  MenuItemLabel *more_, *end_, *book_button_;
  LayerColor* health_bar_;
  Label *heading_, *goal_, *turn_, *player_, *power_, *target_, *intent_, *impact_, *feedback_,
      *hand_info_, *piles_;
};

class PracticeApp final : public Application {
 public:
  bool applicationDidFinishLaunching() override {
    auto director = Director::getInstance();
    // 按 F5 调试时读取工程中的资源，独立运行时读取程序随附的资源。
#ifdef _WIN32
    if (const wchar_t* assets = _wgetenv(L"CARDQUEST_RESOURCES")) {
      FileUtils::getInstance()->addSearchPath(StringWideCharToUtf8(assets), true);
    }
#else
    if (const char* assets = std::getenv("CARDQUEST_RESOURCES")) {
      FileUtils::getInstance()->addSearchPath(assets, true);
    }
#endif
    // 控件都按 960×640 的设计坐标摆放，窗口按同一比例缩放画面和点击位置。
    auto view = GLViewImpl::createWithRect("CardQuest - Bell Strike", {0, 0, 960, 640});
    if (!view) return false;
    director->setOpenGLView(view);
    view->setDesignResolutionSize(960, 640, ResolutionPolicy::SHOW_ALL);
    // 自由练习保留场景，下次进入可继续上次进度。单人试炼每次选人都创建新场景，从角色的起始牌组开始。
    auto scene = CreateMainMenu(
        [practice = RefPtr<Scene>()]() mutable {
          if (!practice) practice = PracticeScene::create();
          if (practice) Director::getInstance()->pushScene(practice.get());
        },
        [](CharacterId id) {
          auto scene = PracticeScene::create();
          if (!scene) {
            core::Run::Get().Reset();
            return;
          }
          scene->StartBuild(id);
          Director::getInstance()->replaceScene(scene);
        },
        [] {
          if (auto demo = PracticeScene::create()) {
            demo->StartRelicDemo();
            Director::getInstance()->pushScene(demo);
          }
        });
    if (!scene) return false;
    director->runWithScene(scene);
    return true;
  }
  void applicationDidEnterBackground() override { Director::getInstance()->stopAnimation(); }
  void applicationWillEnterForeground() override { Director::getInstance()->startAnimation(); }
};
}  // 匿名命名空间

int main() {
  PracticeApp app;
  return app.run();
}
