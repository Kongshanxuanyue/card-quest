#include "HandView.h"

#include <algorithm>
#include <utility>

#include "CardTrial.h"
#include "content/ContentInternal.h"
#include "framework/SceneUtil.h"
#include "framework/SceneUtilInternal.h"
#include "framework/GamePalette.h"

using namespace cocos2d;
namespace {
const Size kFace(144, 195);
constexpr float kSpacing = 154, kZoom = 1.17f;
}  // 匿名命名空间

void HandView::Setup(std::function<void(int, int)> play) {
  play_ = std::move(play);
  for (int i = 0; i < static_cast<int>(slots_.size()); ++i) {
    auto face = MenuItem::create([this, i](Ref*) { play_(slots_[i].id, slots_[i].hand_index); });
    face->setContentSize(kFace);
    face->setCascadeColorEnabled(true);
    // 每个卡位单独使用一个菜单，放大到最前方时，重叠区域的点击也会优先交给它。
    auto menu = Menu::createWithItem(face);
    menu->setPosition(Vec2::ZERO);
    addChild(menu);
    slots_[i].face = face;
  }
  next_ = uiutil::MakePanelButton(this, "翻页  1 / 1", {454, 244}, 130, palette::kPanel, [this] {
    page_ = (page_ + 1) % pages_;
    ShowPage();
  });
  auto mouse = EventListenerMouse::create();
  mouse->onMouseMove = [this](EventMouse* event) {
    if (!getParent()->isVisible()) return;
    const auto point = convertToNodeSpace({event->getCursorX(), event->getCursorY()});
    // 光标仍在放大卡面内时保持预览，防止卡边的移入、移出反复触发。
    if (hovered_ >= 0 && slots_[hovered_].face->getBoundingBox().containsPoint(point)) return;
    for (int i = 0; i < static_cast<int>(slots_.size()); ++i) {
      auto face = slots_[i].face;
      if (face->isVisible() && face->getBoundingBox().containsPoint(point)) {
        Hover(i);
        return;
      }
    }
    Hover(-1);
  };
  getEventDispatcher()->addEventListenerWithSceneGraphPriority(mouse, this);
}

void HandView::DrawFace(Slot& slot, int id) {
  auto face = slot.face;
  face->removeAllChildren();
  slot.id = id;
  const auto& def = core::GetCard(id);
  const Color4B accent(def.type == core::CardType::kAttack ? palette::kOrange : palette::kCyan);
  uiutil::Surface(face, kFace, {72, 97.5f}, palette::kPanel, 14, true);

  uiutil::MakeTitle(face, def.name, 20, {9, 173}, palette::kText)->setAnchorPoint(Vec2::ANCHOR_MIDDLE_LEFT);
  uiutil::Surface(face, {33, 26}, {118, 173}, accent, 13);
  uiutil::MakeLabel(face, std::to_string(def.cost) + "费", 15, {118, 173}, Color3B(palette::kInk));
  uiutil::Surface(face, {128, 74}, {72, 117}, palette::kArtGround, 9);
  const auto path = core::CardArtPath(id);
  if (FileUtils::getInstance()->isFileExist(path)) {
    if (auto art = Sprite::create(path)) {
      const auto size = art->getContentSize();
      art->setScale(std::min(128 / size.width, 74 / size.height));
      art->setPosition(72, 117);
      face->addChild(art);
    }
  }
  // 长说明按三行排版，上方留给插画，下方单独保留可用状态。
  auto effect = uiutil::MakeLeftLabel(face, core::CardEffectText(def), 14, 8, 48, palette::kText);
  effect->setDimensions(128, 62);
  effect->setAlignment(TextHAlignment::LEFT, TextVAlignment::CENTER);
  slot.note = uiutil::MakeLeftLabel(face, "", 12, 9, 14, palette::kMuted);
}

void HandView::Show(const CardTrial& trial, core::CharacterId role, bool build) {
  if (role_ != role || build_ != build) page_ = 0;
  role_ = role;
  build_ = build;
  // 组装每张牌的显示信息。翻页只改变可见范围，不会重新计算效果。
  cards_.clear();
  const auto catalog = build ? std::vector<int>{} : core::CharacterCardIds(role);
  const auto& ids = build ? trial.hand : catalog;
  for (int id : ids) {
    const auto reason = trial.Unavailable(id);
    std::string note = reason.empty() ? "点击打出" : reason;
    if (!build) {
      const auto copies = std::count(trial.hand.begin(), trial.hand.end(), id);
      note = copies ? "在手 ×" + std::to_string(copies) : "未在手中";
      if (copies && !reason.empty() && !trial.Finished()) note += "   " + reason;
    }
    const auto& rules = core::GetTrialCardRules(id);
    if (reason.empty() && (rules.max_block_for_damage || rules.poison_for_energy)) {
      const auto hit = trial.Preview(core::GetCard(id));
      note = rules.max_block_for_damage
          ? std::to_string(hit.damage) + " 伤 · 耗 " + std::to_string(hit.block_spent) + " 盾"
          : std::to_string(hit.damage) + " 伤 · 返 " + std::to_string(hit.energy_gained) + " 能量";
    }
    cards_.push_back({id, reason.empty(), note});
  }
  ShowPage();
}

void HandView::ShowCoop(const std::vector<int>& hand, int energy, const std::string& locked) {
  // 联机时只根据房主发来的手牌、能量显示操作提示，绝不在本地试打一张牌。
  build_ = true;
  cards_.clear();
  for (int id : hand) {
    std::string reason = locked;
    if (reason.empty() && core::GetCard(id).cost > energy) reason = "能量不足";
    cards_.push_back({id, reason.empty(), reason.empty() ? "点击打出" : reason});
  }
  ShowPage();
}

void HandView::ShowPage() {
  ClearHover();
  const int total = static_cast<int>(cards_.size()), capacity = static_cast<int>(slots_.size());
  pages_ = std::max(1, (total + capacity - 1) / capacity);
  page_ = std::min(page_, pages_ - 1);
  next_->setVisible(pages_ > 1);
  if (pages_ > 1) {
    uiutil::SetButtonText(next_, "翻页  " + std::to_string(page_ + 1) + " / " + std::to_string(pages_));
  }
  const int first = page_ * capacity, shown = std::min(capacity, total - first);
  for (int i = 0; i < capacity; ++i) {
    auto& slot = slots_[i];
    slot.face->setVisible(i < shown);
    if (i >= shown) continue;
    const auto& card = cards_[first + i];
    if (slot.id != card.id) DrawFace(slot, card.id);
    slot.hand_index = build_ ? first + i : -1;
    slot.rest.set(480 + (i - (shown - 1) * .5f) * kSpacing, 110);
    slot.face->stopAllActions();
    slot.face->setScale(1);
    slot.face->getParent()->setLocalZOrder(0);
    slot.face->setPosition(slot.rest);
    slot.face->setColor(card.available ? Color3B::WHITE : Color3B(161, 161, 153));
    slot.note->setString(card.note);
  }
}

void HandView::Hover(int index) {
  if (index == hovered_) return;
  if (hovered_ >= 0) {
    auto& last = slots_[hovered_];
    last.face->stopAllActions();
    last.face->getParent()->setLocalZOrder(0);
    if (uiutil::MotionEnabled())
      last.face->runAction(Spawn::create(EaseSineOut::create(MoveTo::create(.13f, last.rest)),
                                         ScaleTo::create(.13f, 1), nullptr));
    else { last.face->setPosition(last.rest); last.face->setScale(1); }
    hovered_ = -1;
  }
  if (index < 0) return;
  hovered_ = index;
  auto& slot = slots_[index];
  // 用放大后的半宽限制中心位置，两端保留边距，卡顶与能量栏之间也留有空隙。
  const float margin = kFace.width * kZoom / 2 + 10;
  const float x = clampf(slot.rest.x, margin, 960 - margin);
  slot.face->stopAllActions();
  slot.face->getParent()->setLocalZOrder(1);
  if (!uiutil::MotionEnabled()) {
    slot.face->setScale(kZoom);
    slot.face->setPosition(x, 124);
    return;
  }
  slot.face->runAction(Spawn::create(MoveTo::create(.10f, {x, 124}),
                                      ScaleTo::create(.10f, kZoom), nullptr));
}

void HandView::PlayFeedback(int id, int hand_index) {
  if (!uiutil::MotionEnabled()) return;
  // 原卡位立即刷新，短暂上移的卡图只负责提示哪张牌已结算，不接收点击。
  for (const auto& slot : slots_) {
    if (!slot.face->isVisible() || slot.id != id || slot.hand_index != hand_index) continue;
    auto art = Sprite::create(core::CardArtPath(id));
    if (!art) return;
    art->setPosition(slot.face->getPosition() + Vec2(0, 26));
    art->setScale(66 / art->getContentSize().height);
    addChild(art, 6);
    art->runAction(Sequence::create(Spawn::create(EaseSineOut::create(MoveBy::create(.23f, {0, 75})),
                                                  FadeOut::create(.23f), nullptr), RemoveSelf::create(), nullptr));
    return;
  }
}

void HandView::ClearHover() {
  if (hovered_ < 0) return;
  auto& slot = slots_[hovered_];
  slot.face->stopAllActions();
  slot.face->setScale(1);
  slot.face->setPosition(slot.rest);
  slot.face->getParent()->setLocalZOrder(0);
  hovered_ = -1;
}

void HandView::onExit() {
  ClearHover();
  Node::onExit();
}
