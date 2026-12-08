#include <algorithm>
#include <cstdlib>
#include <string>
#include <vector>

#include "CardBook.h"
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
const Color3B kPaper(248, 231, 198), kGold(239, 181, 105), kMuted(208, 207, 188);
const Color4B kInk(30, 36, 36, 255);
const Vec2 kWorldCenter(480, 426);

Label* Left(Node* node, const std::string& value, int size, float x, float y,
            const Color3B& color) {
  auto label = uiutil::MakeLabel(node, value, size, {x, y}, color);
  label->setAnchorPoint(Vec2::ANCHOR_MIDDLE_LEFT);
  return label;
}

// 一张可点击卡面关联角色、牌号和状态文字。点击后，战场据此找到对应的手牌。
struct HandCard {
  CharacterId role;
  int id;
  MenuItem* face;
  Label* availability;
};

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
    world_ = Sprite::create("practice/belfry.jpg");
    if (!world_) return false;
    const auto size = world_->getContentSize();
    world_->setScale(1.02f * std::max(960 / size.width, 640 / size.height));
    world_->setPosition(kWorldCenter);
    field_->addChild(world_);

    // 顶部负责角色和页面切换。进入构筑试炼后会锁定所选角色，并把牌册入口换成本局牌组。
    uiutil::MakePanel(field_, {960, 62}, {480, 609}, kInk);
    heading_ = Left(field_, "钟楼练习场", 32, 26, 609, kPaper);
    heading_->setSystemFontName("SimSun");
    warden_ = uiutil::MakeButton(
        field_, "守钟人", {352, 609}, [this] { SwitchRole(CharacterId::kWarrior); }, 18);
    herbalist_ = uiutil::MakeButton(
        field_, "雾药师", {455, 609}, [this] { SwitchRole(CharacterId::kPoisoner); }, 18);
    uiutil::MakeButton(
        field_, "主菜单", {571, 609},
        [this] {
          if (round_) core::Run::Get().Reset();
          Director::getInstance()->popScene();
        },
        17);
    reset_ = uiutil::MakeButton(
        field_, "重新演练", {695, 609},
        [this] {
          Current().Reset(session_.active);
          StopImpact();
          Refresh();
        },
        17);
    book_button_ = uiutil::MakeButton(
        field_, "牌册与规则", {850, 609},
        [this] {
          if (round_)
            Director::getInstance()->pushScene(uiutil::CreateDeckScene(
                deck_, round_ == 1 ? "第一战 · 初始牌组，胜利后可领取一张奖励牌" : "第二战 · " + choice_));
          else
            OpenBook();
        },
        19);

    // 中部左侧显示玩家，右侧显示铜钟耐久和行动意图。先建好控件，每次出牌只刷新数值。
    uiutil::MakePanel(field_, {310, 163}, {179, 466}, {26, 33, 33, 239});
    turn_ = Left(field_, "", 25, 42, 518, kPaper);
    player_ = Left(field_, "", 21, 42, 475, kPaper);
    power_ = Left(field_, "", 17, 42, 434, kMuted);
    goal_ = Left(field_, "目标：击破铜钟", 15, 42, 403, kGold);
    uiutil::MakePanel(field_, {320, 68}, {748, 367}, {26, 33, 33, 247});
    target_ = Left(field_, "", 20, 604, 383, kPaper);
    uiutil::MakePanel(field_, {286, 4}, {747, 364}, {87, 84, 71, 255});
    health_bar_ = uiutil::MakePanel(field_, {286, 4}, {747, 364}, {225, 161, 82, 255});
    intent_ = Left(field_, "", 15, 604, 346, kPaper);
    impact_ = uiutil::MakeLabel(field_, "", 32, {695, 451}, kPaper);
    impact_->enableOutline({38, 34, 29, 255}, 2);

    uiutil::MakePanel(field_, {960, 324}, {480, 162}, kInk);
    feedback_ = Left(field_, "", 17, 26, 294, kPaper);
    feedback_->setDimensions(704, 52);
    feedback_->setAlignment(TextHAlignment::LEFT, TextVAlignment::CENTER);
    // 同一个按钮随战斗状态变换用途。战斗中结束回合，战斗结束后转入领奖或结算。
    end_ = uiutil::MakePanelButton(field_, "结束回合", {853, 295}, 153, {125, 57, 38, 255}, [this] {
      auto& trial = Current();
      if (trial.Finished()) {
        FinishEncounter();
        return;
      }
      const int old_hp = trial.player_hp;
      trial.EndTurn();
      Refresh();
      if (trial.player_hp < old_hp)
        Float("生命 −" + std::to_string(old_hp - trial.player_hp), {184, 480});
    });
    uiutil::MakePanel(field_, {908, 1}, {480, 265}, {89, 91, 76, 255});
    hand_info_ = Left(field_, "", 18, 26, 243, kGold);
    page_button_ = uiutil::MakeButton(
        field_, "翻页  1 / 2", {440, 243},
        [this] {
          ++hand_page_;
          ShowBuildHand();
        },
        17);
    page_button_->setVisible(false);
    piles_ = Left(field_, "", 15, 595, 243, kMuted);
    for (auto role : {CharacterId::kWarrior, CharacterId::kPoisoner}) {
      const auto ids = core::CharacterCardIds(role);
      for (size_t i = 0; i < ids.size(); ++i) MakeHandCard(role, ids[i], i);
    }
    Refresh();
    return true;
  }

  // 选人后从这里开始构筑试炼。复制角色的起始牌组到 deck_，首战奖励只改本局这份副本。
  void StartBuild(CharacterId id) {
    session_.active = id;
    round_ = 1;
    seed_ = core::Run::Get().seed();
    const auto& role = core::GetCharacter(id);
    deck_ = role.deck;
    Current().BeginEncounter(deck_, role.max_hp, role.max_hp, false, seed_, "");
    warden_->setVisible(false);
    herbalist_->setVisible(false);
    reset_->setVisible(false);
    SetButtonText(book_button_, "本局牌组");
    heading_->setString("构筑试炼 · 初鸣");
    Refresh();
  }

 private:
  CardTrial& Current() { return session_.For(session_.active); }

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
    auto offers = core::RewardCardIds(session_.active);
    std::mt19937 rng(seed_ + 1);
    std::shuffle(offers.begin(), offers.end(), rng);
    if (offers.size() > 3) offers.resize(3);
    const std::string relic =
        session_.active == CharacterId::kWarrior ? "bronze_clasp" : "herb_pouch";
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
          next.BeginEncounter(deck_, next.player_hp, next.player_max, true, seed_ + 2, relic);
          next.message = choice_ + "。" + gift.desc;
          heading_->setString("构筑试炼 · 洪钟");
          StopImpact();
          Refresh();
          Director::getInstance()->popScene();
        }));
  }

  void MakeHandCard(CharacterId role, int id, size_t slot) {
    const auto& def = core::GetCard(id);
    // 牌号说明是哪种牌。构筑手牌还在按钮标签里记录实际位置，以便多张同名牌并排时取走玩家点的那一张。
    auto face = MenuItem::create([this, role, id](Ref* sender) {
      Play(role, id, round_ ? static_cast<Node*>(sender)->getTag() : -1);
    });
    face->setContentSize({144, 195});
    face->setCascadeColorEnabled(true);
    auto menu = Menu::createWithItem(face);
    menu->setPosition(Vec2::ZERO);
    field_->addChild(menu);
    face->setPosition(94 + 154.0f * slot, 119);
    uiutil::MakePanel(face, {144, 195}, {72, 97.5f}, {237, 220, 183, 255});
    const Color3B ink(40, 35, 30);
    const Color4B accent =
        def.type == core::CardType::kAttack ? Color4B(142, 60, 41, 255) : Color4B(48, 88, 78, 255);
    Left(face, def.name, 23, 9, 173, ink)->setSystemFontName("SimSun");
    uiutil::MakePanel(face, {33, 27}, {120, 174}, accent);
    uiutil::MakeLabel(face, std::to_string(def.cost) + "费", 15, {120, 174}, kPaper);
    if (auto art = Sprite::create("cards/" + std::to_string(id) + ".jpg")) {
      const auto size = art->getContentSize();
      const float width = std::min(size.width, size.height * 128 / 77);
      const float height = width * 77 / 128;
      art->setTextureRect({(size.width - width) / 2, (size.height - height) / 2, width, height});
      art->setScale(128 / width);
      art->setPosition(72, 116);
      face->addChild(art);
    }
    auto effect = Left(face, core::CardEffectText(def), 14, 8, 49, ink);
    effect->setDimensions(128, 52);
    effect->setAlignment(TextHAlignment::LEFT, TextVAlignment::CENTER);
    auto count = Left(face, "", 13, 8, 13, Color3B(74, 65, 52));
    cards_.push_back({role, id, face, count});
  }

  // 首次打开时把牌册连接到当前演练和出牌函数，以后复用同一层，让玩家返回后接着打。
  void OpenBook() {
    if (!book_) {
      book_ = CardBook::create();
      book_->Setup(
          session_, [this] { CloseBook(); }, [this](CharacterId role, int id) { Play(role, id); });
      addChild(book_, 1);
    }
    field_->setVisible(false);
    book_->Open();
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
        MoveBy::create(.55f, {0, 24}),
        Sequence::create(DelayTime::create(.23f), FadeOut::create(.32f), nullptr), nullptr));
  }

  void Play(CharacterId role, int id, int slot = -1) {
    auto& trial = session_.For(role);
    // 先记下出牌前的耐久和护盾。成功结算后比较前后差值，用实际变化播放飘字和受击动画。
    const int old_hp = trial.target_hp, old_block = trial.block;
    if (!trial.Play(id, slot)) {
      Refresh();
      return;
    }
    session_.active = role;
    CloseBook();
    StopImpact();
    Refresh();
    const auto& card = core::GetCard(id);
    if (trial.target_hp < old_hp) {
      Float("−" + std::to_string(old_hp - trial.target_hp), {676, 446});
      world_->runAction(Sequence::create(MoveBy::create(.05f, {4, 0}),
                                         MoveTo::create(.14f, kWorldCenter), nullptr));
    } else if (trial.block > old_block)
      Float("护盾 +" + std::to_string(trial.block - old_block), {180, 451});
    else if (card.poison)
      Float("中毒 +" + std::to_string(card.poison), {666, 446});
    else if (card.strength)
      Float("力量 +" + std::to_string(card.strength), {180, 451});
  }

  void ShowBuildHand() {
    auto& trial = Current();
    const int total = static_cast<int>(trial.hand.size());
    // 每页最多摆六张。抽牌或出牌后页数可能改变，即使手牌为空也保留一个有效页码。
    const int pages = std::max(1, (total + 5) / 6);
    hand_page_ %= pages;
    page_button_->setVisible(pages > 1);
    if (pages > 1) {
      SetButtonText(page_button_,
                    "翻页  " + std::to_string(hand_page_ + 1) + " / " + std::to_string(pages));
    }
    for (const auto& card : cards_) card.face->setVisible(false);
    const int first = 6 * hand_page_;
    const int shown = std::min(6, total - first);
    for (int i = 0; i < shown; ++i) {
      const int id = trial.hand[first + i];
      // 复用一个尚未显示的同牌号卡面。同一页需要多张同名牌时，每份手牌都要有独立的按钮。
      auto it = std::find_if(cards_.begin(), cards_.end(), [id](const HandCard& c) {
        return c.id == id && !c.face->isVisible();
      });
      if (it == cards_.end()) {
        MakeHandCard(session_.active, id, 0);
        it = cards_.end() - 1;
      }
      // 按钮保存整手牌中的位置。翻到第二页后，点第一张仍要使用手牌下标 6。
      it->face->setTag(first + i);
      it->face->setVisible(true);
      it->face->setPositionX(480.f + (i - (shown - 1) * .5f) * 154);
      const auto reason = trial.Unavailable(id);
      it->face->setColor(reason.empty() ? Color3B::WHITE : Color3B(161, 161, 153));
      it->availability->setString(reason.empty() ? "点击打出" : reason);
    }
  }

  // 把当前角色的战斗状态写回标签、血条和按钮。构筑试炼逐张展示手牌，自由练习按牌种显示在手份数。
  void Refresh() {
    auto& trial = Current();
    warden_->setColor(session_.active == CharacterId::kWarrior ? kGold : kMuted);
    herbalist_->setColor(session_.active == CharacterId::kPoisoner ? kGold : kMuted);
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
    intent_->setString(trial.Finished()
                           ? (trial.target_hp == 0 ? "胜利 · 铜钟已击破" : "落败 · 生命耗尽")
                           : "意图 · " + intent + "     中毒 " + std::to_string(trial.poison) +
                                 " 层");
    if (round_) {
      goal_->setString(trial.Finished() ? (trial.target_hp ? "生命耗尽" : "铜钟已击破")
                                        : "现在结束回合，预计损失 " +
                                              std::to_string(trial.ProjectedLoss()) + " 生命");
      SetButtonText(end_, !trial.Finished()
                              ? "结束回合"
                              : (trial.target_hp == 0 && round_ == 1 ? "领取战利品" : "查看结算"));
    }
    feedback_->setString(trial.message);
    end_->setEnabled(round_ || !trial.Finished());
    hand_info_->setString("能量  " + std::to_string(trial.energy) + " / 3       手牌  " +
                          std::to_string(trial.hand.size()));
    piles_->setString("抽牌堆  " + std::to_string(trial.draw_pile.size()) + "     弃牌堆  " +
                      std::to_string(trial.discard.size()));
    if (round_) {
      ShowBuildHand();
      return;
    }
    for (const auto& card : cards_) {
      const auto count = std::count(trial.hand.begin(), trial.hand.end(), card.id);
      const bool visible = card.role == session_.active;
      card.face->setVisible(visible);
      if (!visible) continue;
      const bool playable = trial.Unavailable(card.id).empty();
      card.face->setColor(playable ? Color3B::WHITE : Color3B(161, 161, 153));
      auto note = count ? "在手 ×" + std::to_string(count) : "未在手中";
      if (count && !playable && !trial.Finished()) {
        note += trial.energy < core::GetCard(card.id).cost ? "   缺能量" : "   需中毒";
      }
      card.availability->setString(note);
    }
  }

  TrialSession session_;
  int round_ = 0;  // 0 表示自由练习，1 和 2 分别表示构筑试炼的第一战和第二战。
  int hand_page_ = 0;
  unsigned seed_ = 0;
  bool leaving_ = false;
  std::vector<int> deck_;
  std::string choice_ = "首战尚未取得战利品";
  Node* field_ = nullptr;
  CardBook* book_ = nullptr;
  Sprite* world_ = nullptr;
  MenuItemLabel *warden_, *herbalist_, *end_, *reset_, *book_button_, *page_button_;
  LayerColor* health_bar_;
  Label *heading_, *goal_, *turn_, *player_, *power_, *target_, *intent_, *impact_, *feedback_,
      *hand_info_, *piles_;
  std::vector<HandCard> cards_;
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
          scene->StartBuild(id);
          Director::getInstance()->replaceScene(scene);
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
