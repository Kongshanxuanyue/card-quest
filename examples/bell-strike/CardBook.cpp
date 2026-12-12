#include "CardBook.h"

#include <algorithm>
#include <utility>

#include "CardTrial.h"
#include "content/ContentInternal.h"
#include "framework/GamePalette.h"
#include "framework/SceneUtil.h"
#include "framework/SceneUtilInternal.h"

using namespace cocos2d;
using core::CharacterId;
namespace {
constexpr int kRowsPerPage = 6;
using namespace palette;
}  // 匿名命名空间

void CardBook::Setup(TrialSession& session, std::function<void()> close,
                     std::function<void(CharacterId, int)> play) {
  // 借用战场的演练状态，保存战场传来的出牌回调。牌册里使用的也是当前手牌和能量。
  session_ = &session;
  play_ = std::move(play);
  uiutil::PageGround(this);
  uiutil::BackButton(this, close);
  const Vec2 role_center(798, 595);
  const float segment_width = 112;
  const Vec2 half_segment(segment_width / 2, 0);
  uiutil::Surface(this, {2 * segment_width + 8, 48}, role_center, kPanel, 24, true);
  role_mark_ = uiutil::Surface(this, {segment_width, 40}, role_center - half_segment,
                               kSecondary, 20, true);
  uiutil::MakeLeftLabel(this, "常规牌册", 36, 96, 595, kText);
  warden_ = uiutil::MakeSegmentButton(this, "守钟人", role_center - half_segment, segment_width,
                                      [this] { Browse(CharacterId::kWarrior); });
  herbalist_ = uiutil::MakeSegmentButton(this, "雾药师", role_center + half_segment, segment_width,
                                         [this] { Browse(CharacterId::kPoisoner); });
  uiutil::Surface(this, {228, 448}, {146, 311}, kPanel, 20, true);

  uiutil::MakeLeftLabel(this, "牌名", 17, 48, 509, kMuted);
  uiutil::MakeLeftLabel(this, "在手", 17, 207, 509, kMuted);
  highlight_ = uiutil::Surface(this, {206, 46}, {146, 455}, kSecondary, 15);
  for (auto role : {CharacterId::kWarrior, CharacterId::kPoisoner}) {
    const auto ids = core::CharacterCardIds(role);
    for (size_t i = 0; i < ids.size(); ++i) {
      const int id = ids[i];
      const float y = 455.0f - 52 * (i % kRowsPerPage);
      auto item = uiutil::MakeButton(
          this, core::GetCard(id).name, {92, y},
          [this, id] {
            selected_ = id;
            Refresh();
          },
          19);
      rows_.push_back({role, id, static_cast<int>(i / kRowsPerPage), y, item,
                       uiutil::MakeLeftLabel(this, "", 19, 217, y, kCyan), nullptr});
    }
  }
  // 左栏底边在 87。翻页区固定在六行牌名下方，换到不足六行的一页时也留在原位。
  next_ = uiutil::MakePanelButton(this, "翻页  1 / 1", {146, 123}, 170, kSecondary,
                                  [this] { Browse(browsing_, page_ + 1); });
  instruction_ = uiutil::MakeLabel(this, "", 16, {409, 112}, kCyan);
  uiutil::Surface(this, {370, 420}, {744, 310}, kPanel, 20, true);
  uiutil::MakeLeftLabel(this, "演练规则", 25, 579, 477, kText);
  uiutil::MakeLeftLabel(this, "击破铜钟获胜，生命归零落败。", 17, 579, 434, kText);
  uiutil::MakeLeftLabel(this, "开局每种牌各一张，出牌消耗卡面费用。", 16, 579, 400, kMuted);
  uiutil::MakeLeftLabel(this, "结束回合时，剩余手牌进入弃牌堆。", 16, 579, 366, kMuted);
  uiutil::MakeLeftLabel(this, "铜钟先按毒层掉耐久，再减少一层毒。", 16, 579, 332, kMuted);
  uiutil::MakeLeftLabel(this, "铜钟若存活，回击 6 点，护盾先抵伤。", 16, 579, 298, kMuted);
  uiutil::MakeLeftLabel(this, "余盾随后清空。「压梁式」可留盾一次。", 16, 579, 264, kMuted);
  uiutil::MakeLeftLabel(this, "新回合恢复 3 能量，抽 5 张牌。", 16, 579, 230, kMuted);
  uiutil::MakeLeftLabel(this, "抽牌堆空时，洗混弃牌堆继续抽。", 16, 579, 196, kMuted);
  uiutil::MakeLeftLabel(this, "力量增加每击伤害，持续到演练结束。", 16, 579, 162, kMuted);
  uiutil::MakeLeftLabel(this, "易伤使每击增伤一半，铜钟行动后减一层。", 16, 579, 128, kMuted);
  uiutil::MakePanel(this, {960, 65}, {480, 32.5f}, kInk);
  status_ = uiutil::MakeLeftLabel(this, "", 16, 38, 32, kText);
}

void CardBook::Open() {
  Browse(session_->active);
  setVisible(true);
}

// 切换标签只更新正在浏览的角色和选中行。玩家点卡面并成功出牌后，战场才切换当前角色。
void CardBook::Browse(CharacterId role, int page) {
  browsing_ = role;
  const auto target = (role == CharacterId::kWarrior ? warden_ : herbalist_)->getPosition();
  role_mark_->stopAllActions();
  if (isVisible() && uiutil::MotionEnabled())
    role_mark_->runAction(EaseSineOut::create(MoveTo::create(.16f, target)));
  else role_mark_->setPosition(target);
  // 翻页时选中本页第一种牌，避免中央卡面仍指向上一页隐藏的行。
  const int count = static_cast<int>(std::count_if(rows_.begin(), rows_.end(),
      [role](const Row& row) { return row.role == role; }));
  const int pages = std::max(1, (count + kRowsPerPage - 1) / kRowsPerPage);
  page_ = page % pages;
  next_->setVisible(pages > 1);
  if (pages > 1) uiutil::SetButtonText(next_,
      "翻页  " + std::to_string(page_ + 1) + " / " + std::to_string(pages));
  const auto first = std::find_if(rows_.begin(), rows_.end(), [this](const Row& r) {
    return r.role == browsing_ && r.page == page_;
  });
  selected_ = first == rows_.end() ? -1 : first->id;
  highlight_->setVisible(selected_ >= 0);
  Refresh();
}

void CardBook::Refresh() {
  auto& trial = session_->For(browsing_);
  warden_->setColor(browsing_ == CharacterId::kWarrior ? kCyan : kMuted);
  herbalist_->setColor(browsing_ == CharacterId::kPoisoner ? kCyan : kMuted);
  // 向该角色的演练状态查询不能出牌的原因，让卡面是否可点和下方提示使用同一套规则。
  const auto reason = trial.Unavailable(selected_);
  for (auto& row : rows_) {
    const bool visible = row.role == browsing_ && row.page == page_;
    const bool current = visible && row.id == selected_;
    row.select->setVisible(visible);
    row.select->setColor(current ? kCyan : kText);
    row.count->setVisible(visible);
    if (visible)
      row.count->setString(
          std::to_string(std::count(trial.hand.begin(), trial.hand.end(), row.id)));
    // 点左侧牌名只预览。中央卡面的回调才会把角色和牌号交给战场执行。
    if (current && !row.face) {
      const int id = row.id;
      const auto role = row.role;
      row.face = uiutil::MakeBigCardButton(
          this, id, {409, 315}, [this, role, id] { play_(role, id); }, true, "");
    }
    if (row.face) {
      row.face->setVisible(current);
      row.face->setEnabled(current && reason.empty());
    }
    if (current) highlight_->setPositionY(row.y);
  }
  instruction_->setString(!reason.empty()                 ? reason
                          : browsing_ == session_->active ? "点击卡面，打出并返回战场"
                                                          : "点击卡面，切换角色并出牌");
  status_->setString(core::CharacterName(browsing_) + "   第 " + std::to_string(trial.turn) +
                     " 回合     能量 " + std::to_string(trial.energy) + "     铜钟 " +
                     std::to_string(trial.target_hp) + " / " + std::to_string(trial.target_max) +
                     "          两名角色各自保留演练进度。");
}
