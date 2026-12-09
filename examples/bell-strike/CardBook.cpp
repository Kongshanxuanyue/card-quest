#include "CardBook.h"

#include <algorithm>
#include "content/ContentInternal.h"
#include "framework/SceneUtil.h"

using namespace cocos2d;
using core::CharacterId;
namespace {
constexpr int kRowsPerPage = 6;
const Color3B kCream(246, 228, 191), kDim(207, 204, 184), kGold(239, 178, 100);
Label* Text(Node* parent, const std::string& s, int size, float x, float y, Color3B color = kDim) {
  auto label = uiutil::MakeLabel(parent, s, size, {x, y}, color);
  label->setAnchorPoint(Vec2::ANCHOR_MIDDLE_LEFT);
  return label;
}
}  // 匿名命名空间

void CardBook::Setup(TrialSession& session, std::function<void()> close,
                     std::function<void(CharacterId, int)> play) {
  // 借用战场的演练状态，保存战场传来的出牌回调。牌册里使用的也是当前手牌和能量。
  session_ = &session;
  play_ = std::move(play);
  uiutil::MakePanel(this, {960, 640}, {480, 320}, {30, 37, 37, 255});
  Text(this, "常规牌册", 38, 38, 588, kCream)->setSystemFontName("SimSun");
  warden_ =
      uiutil::MakeButton(this, "守钟人", {328, 585}, [this] { Browse(CharacterId::kWarrior); }, 19);
  herbalist_ = uiutil::MakeButton(
      this, "雾药师", {454, 585}, [this] { Browse(CharacterId::kPoisoner); }, 19);
  uiutil::MakeButton(this, "返回练习场", {854, 585}, close, 19);
  uiutil::MakePanel(this, {884, 1}, {480, 545}, {98, 98, 80, 255});
  Text(this, "牌名", 17, 48, 509);
  Text(this, "在手", 17, 207, 509);
  highlight_ = uiutil::MakePanel(this, {213, 47}, {146, 450}, {69, 76, 64, 255});
  for (auto role : {CharacterId::kWarrior, CharacterId::kPoisoner}) {
    const auto ids = core::CharacterCardIds(role);
    for (size_t i = 0; i < ids.size(); ++i) {
      const int id = ids[i];
      const float y = 455.0f - 58 * (i % kRowsPerPage);
      auto item = uiutil::MakeButton(
          this, core::GetCard(id).name, {92, y},
          [this, id] {
            selected_ = id;
            Refresh();
          },
          19);
      rows_.push_back({role, id, static_cast<int>(i / kRowsPerPage), y, item,
                       Text(this, "", 19, 217, y, kGold), nullptr});
    }
  }
  next_ = uiutil::MakeButton(this, "翻页  1 / 1", {145, 94},
                             [this] { Browse(browsing_, page_ + 1); }, 17);
  instruction_ = uiutil::MakeLabel(this, "", 16, {409, 112}, kGold);
  uiutil::MakePanel(this, {351, 399}, {744, 308}, {45, 56, 54, 255});
  Text(this, "演练规则", 25, 589, 477, kCream)->setSystemFontName("SimSun");
  Text(this, "击破铜钟获胜，生命归零落败。", 17, 589, 434, kCream);
  Text(this, "开局每种牌各一张，出牌消耗卡面费用。", 16, 589, 400);
  Text(this, "结束回合时，剩余手牌进入弃牌堆。", 16, 589, 366);
  Text(this, "铜钟先按毒层掉耐久，再减少一层毒。", 16, 589, 332);
  Text(this, "铜钟若存活，回击 6 点，护盾先抵伤。", 16, 589, 298);
  Text(this, "余盾随后清空。「压梁式」可留盾一次。", 16, 589, 264);
  Text(this, "新回合恢复 3 能量，抽 5 张牌。", 16, 589, 230);
  Text(this, "抽牌堆空时，洗混弃牌堆继续抽。", 16, 589, 196);
  Text(this, "力量增加每击伤害，持续到演练结束。", 16, 589, 162);
  Text(this, "易伤使每击增伤一半，铜钟行动后减一层。", 16, 589, 128);
  uiutil::MakePanel(this, {960, 65}, {480, 32.5f}, {22, 28, 29, 255});
  status_ = Text(this, "", 16, 38, 32, kCream);
}

void CardBook::Open() {
  Browse(session_->active);
  setVisible(true);
}

// 切换标签只更新正在浏览的角色和选中行。玩家点卡面并成功出牌后，战场才切换当前角色。
void CardBook::Browse(CharacterId role, int page) {
  browsing_ = role;
  // 翻页时选中本页第一种牌，避免中央卡面仍指向上一页隐藏的行。
  const int count = static_cast<int>(std::count_if(rows_.begin(), rows_.end(),
      [role](const Row& row) { return row.role == role; }));
  const int pages = std::max(1, (count + kRowsPerPage - 1) / kRowsPerPage);
  page_ = page % pages;
  next_->setVisible(pages > 1);
  if (pages > 1) static_cast<Label*>(next_->getLabel())->setString(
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
  warden_->setColor(browsing_ == CharacterId::kWarrior ? kGold : kDim);
  herbalist_->setColor(browsing_ == CharacterId::kPoisoner ? kGold : kDim);
  // 向该角色的演练状态查询不能出牌的原因，让卡面是否可点和下方提示使用同一套规则。
  const auto reason = trial.Unavailable(selected_);
  for (auto& row : rows_) {
    const bool visible = row.role == browsing_ && row.page == page_;
    const bool current = visible && row.id == selected_;
    row.select->setVisible(visible);
    row.select->setColor(current ? kGold : kCream);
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
    if (current) highlight_->setPositionY(row.y - 23.5f);
  }
  instruction_->setString(!reason.empty()                 ? reason
                          : browsing_ == session_->active ? "点击卡面，打出并返回战场"
                                                          : "点击卡面，切换角色并出牌");
  status_->setString(core::CharacterName(browsing_) + "   第 " + std::to_string(trial.turn) +
                     " 回合     能量 " + std::to_string(trial.energy) + "     铜钟 " +
                     std::to_string(trial.target_hp) + " / " + std::to_string(trial.target_max) +
                     "          两名角色各自保留演练进度。");
}
