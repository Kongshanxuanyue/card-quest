#include "HandView.h"

#include <algorithm>
#include "content/ContentInternal.h"
#include "framework/SceneUtil.h"

using namespace cocos2d;
namespace {
const Size kFace(144, 195);
constexpr float kSpacing = 154, kZoom = 1.17f;

Label* Left(Node* parent, const std::string& text, int size, float x, float y, Color3B color) {
  auto label = uiutil::MakeLabel(parent, text, size, {x, y}, color);
  label->setAnchorPoint(Vec2::ANCHOR_MIDDLE_LEFT);
  return label;
}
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
  next_ = uiutil::MakeButton(this, "翻页  1 / 1", {440, 251}, [this] {
    page_ = (page_ + 1) % pages_;
    Show(*trial_, role_, build_);
  }, 17);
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
  const Color3B ink(40, 35, 30);
  const Color4B accent = def.type == core::CardType::kAttack ? Color4B(142, 60, 41, 255)
                                                            : Color4B(48, 88, 78, 255);
  uiutil::MakePanel(face, kFace, {72, 97.5f}, {237, 220, 183, 255});
  Left(face, def.name, 23, 9, 173, ink)->setSystemFontName("SimSun");
  uiutil::MakePanel(face, {33, 27}, {120, 174}, accent);
  uiutil::MakeLabel(face, std::to_string(def.cost) + "费", 15, {120, 174}, {248, 231, 198});
  const auto path = core::CardArtPath(id);
  if (FileUtils::getInstance()->isFileExist(path)) {
    if (auto art = Sprite::create(path)) {
      const auto size = art->getContentSize();
      const float w = std::min(size.width, size.height * 128 / 74), h = w * 74 / 128;
      art->setTextureRect({(size.width - w) / 2, (size.height - h) / 2, w, h});
      art->setScale(128 / w);
      art->setPosition(72, 117);
      face->addChild(art);
    }
  }
  // 长说明按三行排版，上方留给插画，下方单独保留可用状态。
  auto effect = Left(face, core::CardEffectText(def), 14, 8, 48, ink);
  effect->setDimensions(128, 62);
  effect->setAlignment(TextHAlignment::LEFT, TextVAlignment::CENTER);
  slot.note = Left(face, "", 12, 8, 9, {74, 65, 52});
}

void HandView::Show(const CardTrial& trial, core::CharacterId role, bool build) {
  ClearHover();
  if (trial_ != &trial || role_ != role || build_ != build) page_ = 0;
  trial_ = &trial;
  role_ = role;
  build_ = build;
  // 构筑模式逐张展示实际手牌；练习模式每种牌占一个卡位，并注明当前持有份数。
  const auto catalog = build ? std::vector<int>{} : core::CharacterCardIds(role);
  const auto& ids = build ? trial.hand : catalog;
  const int total = static_cast<int>(ids.size()), capacity = static_cast<int>(slots_.size());
  pages_ = std::max(1, (total + capacity - 1) / capacity);
  page_ = std::min(page_, pages_ - 1);
  next_->setVisible(pages_ > 1);
  if (pages_ > 1) {
    auto label = static_cast<Label*>(next_->getLabel());
    label->setString("翻页  " + std::to_string(page_ + 1) + " / " + std::to_string(pages_));
  }
  const int first = page_ * capacity, shown = std::min(capacity, total - first);
  for (int i = 0; i < capacity; ++i) {
    auto& slot = slots_[i];
    slot.face->setVisible(i < shown);
    if (i >= shown) continue;
    const int id = ids[first + i];
    if (slot.id != id) DrawFace(slot, id);
    slot.hand_index = build ? first + i : -1;
    slot.rest.set(480 + (i - (shown - 1) * .5f) * kSpacing, 110);
    slot.face->setPosition(slot.rest);
    const auto reason = trial.Unavailable(id);
    slot.face->setColor(reason.empty() ? Color3B::WHITE : Color3B(161, 161, 153));
    std::string note = reason.empty() ? "点击打出" : reason;
    if (!build) {
      const auto copies = std::count(trial.hand.begin(), trial.hand.end(), id);
      note = copies ? "在手 ×" + std::to_string(copies) : "未在手中";
      if (copies && !reason.empty() && !trial.Finished()) note += "   " + reason;
    }
    slot.note->setString(note);
  }
}

void HandView::Hover(int index) {
  if (index == hovered_) return;
  ClearHover();
  if (index < 0) return;
  hovered_ = index;
  auto& slot = slots_[index];
  // 用放大后的半宽限制中心位置，两端保留边距，卡顶与能量栏之间也留有空隙。
  const float margin = kFace.width * kZoom / 2 + 10;
  const float x = clampf(slot.rest.x, margin, 960 - margin);
  slot.face->getParent()->setLocalZOrder(1);
  slot.face->runAction(Spawn::create(MoveTo::create(.10f, {x, 124}),
                                      ScaleTo::create(.10f, kZoom), nullptr));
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
