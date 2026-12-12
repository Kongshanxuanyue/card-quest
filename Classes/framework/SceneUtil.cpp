#include "SceneUtil.h"

#include <algorithm>
#include "ui/UIScale9Sprite.h"
#ifdef _WIN32
#include <windows.h>
#endif

#include "GamePalette.h"
#include "SceneUtilInternal.h"
#include "content/Content.h"
#include "content/ContentInternal.h"

namespace uiutil {
using namespace cocos2d;
namespace {

Label* GameLabel(const std::string& text, int size, bool title) {
  const char* path = title ? "practice/fonts/SourceHanSerifCN-Bold.otf" :
                             "practice/fonts/SourceHanSansCN-Medium.otf";
  auto label = Label::createWithTTF(text, path, size);
  if (!label) return Label::createWithSystemFont(text, kFont, size);
  label->setLineHeight(size * 1.25f);
  return label;
}

// 九宫格只拉伸中段，圆角在按钮、面板和卡片上保持一致。
Node* Skin(const char* path, Size size, float radius) {
  auto sprite = ui::Scale9Sprite::create(Rect(26, 26, 12, 12), path);
  if (!sprite) return Node::create();
  const float scale = radius / 24.f;
  sprite->setContentSize(Size(size.width / scale, size.height / scale));
  sprite->setScale(scale);
  return sprite;
}

constexpr int kPressAction = 25;

// 点击范围由菜单管理，按下轻压、松开回弹；取消点击时也能回到初始大小。
class PressItem final : public MenuItemLabel {
 public:
  CREATE_FUNC(PressItem);

  static PressItem* Make(Label* label, const std::function<void()>& click) {
    auto item = PressItem::create();
    item->initWithLabel(label, [click](Ref*) { if (click) click(); });
    return item;
  }
  void selected() override {
    if (!isEnabled()) return;
    MenuItem::selected();
    if (auto light = getChildByName("light")) light->setVisible(true);
    stopActionByTag(kPressAction);
    if (MotionEnabled()) {
      auto press = EaseSineOut::create(ScaleTo::create(.09f, .96f));
      press->setTag(kPressAction);
      runAction(press);
    }
  }
  void unselected() override {
    MenuItem::unselected();
    if (auto light = getChildByName("light")) light->setVisible(false);
    stopActionByTag(kPressAction);
    if (!MotionEnabled()) { setScale(1); return; }
    auto release = EaseBackOut::create(ScaleTo::create(.22f, 1));
    release->setTag(kPressAction);
    runAction(release);
  }
  void activate() override { MenuItem::activate(); }

  void onExit() override {
    // 切换页面会暂停旧场景的动画。先收起光斑、结束按压，避免返回时重放回弹。
    if (auto glint = getChildByName("glint")) glint->setVisible(false);
    if (getActionByTag(kPressAction)) {
      stopActionByTag(kPressAction);
      setScale(1);
    }
    MenuItemLabel::onExit();
  }
};

void PressLight(MenuItemLabel* item, float radius) {
  auto light = Surface(item, item->getContentSize(), item->getContentSize() / 2,
                       {255, 255, 255, 33}, radius);
  light->setName("light");
  light->setLocalZOrder(5);
  light->setVisible(false);
}

// 光斑只随正在指向的按钮移动。移动范围收在圆角内，不会照亮旁边的按钮。
void PointerLight(MenuItemLabel* item) {
  auto light = Sprite::create("practice/glint.png");
  if (!light) return;
  const auto size = item->getContentSize();
  const float width = std::min(size.width - 12, 94.f);
  light->setScaleX(width / 64);
  light->setScaleY(34.f / 64);
  light->setVisible(false);
  item->addChild(light, 1, "glint");
  auto mouse = EventListenerMouse::create();
  mouse->onMouseMove = [item, light, size, width](EventMouse* e) {
    const auto p = item->convertToNodeSpace({e->getCursorX(), e->getCursorY()});
    bool inside = item->isEnabled() && Rect(0, 0, size.width, size.height).containsPoint(p);
    for (Node* n = item; inside && n; n = n->getParent()) inside = n->isVisible();
    light->setVisible(inside);
    if (inside) light->setPosition(clampf(p.x, width/2, size.width-width/2),
                                   clampf(p.y, 19.f, size.height-19.f));
  };
  item->getEventDispatcher()->addEventListenerWithSceneGraphPriority(mouse, item);
}

void StylePanelButton(MenuItemLabel* item, float width, Color4B color) {
  // 彩色底板和点击区域共用尺寸与中心点，保证按钮边缘看得见的地方也能点。
  const Size size(width, 48);
  const bool primary = color == palette::kPrimary;
  auto label = static_cast<Label*>(item->getLabel());
  item->setContentSize(size);
  Surface(item, size, size / 2, color, 24, !primary)->setName("panel");
  label->setLocalZOrder(3);
  label->setTextColor(primary ? Color4B(palette::kInk) : Color4B(palette::kText));
  label->setAnchorPoint(Vec2::ANCHOR_MIDDLE);
  // 思源黑体在行框内偏低，仅上移字形，保留整个胶囊的点击范围。
  label->setPosition(width / 2, size.height / 2 + 3);
  PressLight(item, 24);
  PointerLight(item);
}

// Menu 负责监听触摸事件。
// 把菜单放在父节点原点，按钮位置就可以直接使用父节点坐标。
MenuItemLabel* AddItem(Node* parent, Label* label, const Vec2& position,
                       const std::function<void()>& on_click) {
  auto item = PressItem::Make(label, on_click);
  auto menu = Menu::createWithItem(item);
  menu->setPosition(Vec2::ZERO);
  parent->addChild(menu);
  item->setPosition(position);
  return item;
}

}  // 匿名命名空间

bool MotionEnabled() {
#ifdef _WIN32
  BOOL enabled = TRUE;
  return !SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &enabled, 0) || enabled;
#else
  return true;
#endif
}

void Reveal(Node* node, float distance) {
  // 当前坐标就是布局终点，只移动入场的短距离。
  if (!MotionEnabled()) return;
  const auto end = node->getPosition();
  node->setPosition(end - Vec2(0, distance));
  node->runAction(EaseCubicActionOut::create(MoveTo::create(.26f, end)));
}

Node* Surface(Node* parent, Size size, Vec2 center, Color4B color, float radius, bool rim) {
  auto group = Node::create();
  group->setPosition(center);
  group->setCascadeOpacityEnabled(true);
  group->setCascadeColorEnabled(true);
  parent->addChild(group);
  auto body = Skin("practice/round.png", size, radius);
  body->setColor(Color3B(color));
  body->setOpacity(color.a);
  group->addChild(body, 0, "fill");
  if (rim) group->addChild(Skin("practice/edge.png", size, radius), 0, "rim");
  return group;
}

// 只为玻璃覆盖的区域使用低分辨率模糊图，实时文字和手牌始终清晰。
void Frost(Node* parent, Size size, Vec2 center, float radius, Vec2 art_center, float art_width) {
  auto art = Sprite::create("practice/belfry-frost.jpg");
  if (art) {
    auto mask = Skin("practice/round.png", size, radius);
    auto clip = ClippingNode::create(mask);
    clip->setAlphaThreshold(.45f);
    clip->setPosition(center);
    parent->addChild(clip);
    art->setScale(art_width / art->getContentSize().width);
    art->setPosition(art_center - center);
    clip->addChild(art);
  }
  Surface(parent, size, center, palette::kGlass, radius, true);
}

void RoundedArt(Node* parent, const std::string& path, Size size, Vec2 center, float radius) {
  auto art = Sprite::create(path);
  if (!art) return;
  auto clip = ClippingNode::create(Skin("practice/round.png", size, radius));
  clip->setAlphaThreshold(.45f);
  clip->setPosition(center);
  parent->addChild(clip);
  const auto src = art->getContentSize();
  art->setScale(std::max(size.width / src.width, size.height / src.height));
  clip->addChild(art);
}

void PageGround(Node* parent) {
  MakePanel(parent, {960, 640}, {480, 320}, palette::kInk);
  if (auto art = Sprite::create("practice/belfry-frost.jpg")) {
    art->setPosition(480, 320);
    art->setScale(960 / art->getContentSize().width);
    art->setOpacity(54);
    parent->addChild(art);
  }
}

void BackButton(Node* parent, const std::function<void()>& action) {
  auto item = MakePanelButton(parent, "", {54, 595}, 48, palette::kSecondary, action);
  auto mark = DrawNode::create();
  const Color4F white{Color4B(palette::kText)};
  mark->drawSegment({27, 32}, {19, 24}, 1.6f, white);
  mark->drawSegment({19, 24}, {27, 16}, 1.6f, white);
  item->addChild(mark, 2);
}

Label* MakeLabel(Node* parent, const std::string& text, int size,
                 const Vec2& position, const Color3B& color) {
  auto label = GameLabel(text, size, size >= 28);
  label->setTextColor(Color4B(color));
  label->setPosition(position);
  parent->addChild(label);
  return label;
}

Label* MakeLeftLabel(Node* parent, const std::string& text, int size, float x, float y,
                     const Color3B& color) {
  auto label = MakeLabel(parent, text, size, {x, y}, color);
  label->setAnchorPoint(Vec2::ANCHOR_MIDDLE_LEFT);
  return label;
}

Label* MakeTitle(Node* parent, const std::string& text, int size, Vec2 position, Color3B color) {
  auto label = GameLabel(text, size, true);
  label->setTextColor(Color4B(color));
  label->setPosition(position);
  parent->addChild(label);
  return label;
}

LayerColor* MakePanel(Node* parent, const Size& size, const Vec2& center,
                      const Color4B& color) {
  // 调用方给出中心点，而纯色面板用左下角定位，所以要分别减去半宽和半高。
  auto panel = LayerColor::create(color, size.width, size.height);
  panel->setPosition(center - Vec2(size.width / 2, size.height / 2));
  parent->addChild(panel);
  return panel;
}

MenuItemLabel* MakeButton(Node* parent, const std::string& text, const Vec2& position,
                          const std::function<void()>& on_click, int size) {
  auto label = GameLabel(text, size, size >= 28);
  auto item = AddItem(parent, label, position, on_click);
  // 文字四周各留出水平 16、垂直 9 的点击余量，短按钮也容易点中。
  const auto bounds = label->getContentSize();
  // 大厅等独立场景使用玻璃胶囊，宽度随字号和文字增长。列表行内保留轻量文字按钮。
  if (dynamic_cast<Scene*>(parent)) {
    const float width = std::max(size >= 20 ? 196.f : 140.f, bounds.width + 36);
    StylePanelButton(item, width, size >= 22 ? palette::kPrimary : palette::kSecondary);
    return item;
  }
  item->setContentSize({bounds.width + 32, std::max(44.f, bounds.height + 12)});
  label->setAnchorPoint(Vec2::ANCHOR_MIDDLE);
  label->setPosition(item->getContentSize() / 2);
  PressLight(item, 18);
  return item;
}

MenuItemLabel* MakeSegmentButton(Node* parent, const std::string& text, Vec2 center, float width,
                                 const std::function<void()>& action) {
  auto label = GameLabel(text, 18, false);
  auto item = AddItem(parent, label, center, action);
  item->setContentSize({width, 44});
  label->setAnchorPoint(Vec2::ANCHOR_MIDDLE);
  // 思源黑体 18 号的字形比行框中心低约 3 像素，只上移文字，点击区保持居中。
  label->setPosition(width / 2, 22 + 3);
  label->setLocalZOrder(3);
  PressLight(item, 20);
  return item;
}

MenuItemLabel* MakeBigCardButton(Node* parent, int card_id, const Vec2& position,
                                 const std::function<void()>& on_click,
                                 bool enabled, const std::string& extra) {
  const auto& card = core::GetCard(card_id);
  const Color3B accent = card.type == core::CardType::kSkill
      ? palette::kCyan : palette::kOrange;
  auto title = GameLabel(card.name, 27, true);
  // 用整张卡作为一个按钮。卡图、费用和说明都放在按钮内部，点击任一处都会选中同一张牌。
  auto item = AddItem(parent, title, position, on_click);
  item->setContentSize({224, 344});
  item->setDisabledColor({223, 219, 211});

  Surface(item, {224, 344}, {112, 172}, palette::kPanel, 21, true);

  const auto art_path = core::CardArtPath(card_id);
  const float edge = extra.empty() ? 194 : 182;
  RoundedArt(item, art_path, {edge, edge}, {112, extra.empty() ? 180.f : 195.f}, 13);
  title->setLocalZOrder(3);
  title->setAnchorPoint(Vec2::ANCHOR_MIDDLE_LEFT);
  title->setPosition(13, 311);
  title->setTextColor(Color4B(palette::kText));
  Surface(item, {42, 32}, {188, 312}, Color4B(accent), 16);
  MakeLabel(item, std::to_string(card.cost) + "费", 19, {188, 312}, Color3B(palette::kInk));
  auto type = MakeLabel(item, card.type == core::CardType::kAttack ? "攻击" : "技能",
                        14, {13, extra.empty() ? 59.f : 84.f}, accent);
  type->setAnchorPoint(Vec2::ANCHOR_MIDDLE_LEFT);
  auto effect = MakeLabel(item, core::CardEffectText(card), 17, {13, extra.empty() ? 29.0f : 52.0f}, palette::kText);
  effect->setDimensions(198, 48);
  effect->setAlignment(TextHAlignment::LEFT, TextVAlignment::CENTER);
  effect->setAnchorPoint(Vec2::ANCHOR_MIDDLE_LEFT);
  if (!extra.empty()) MakeLabel(item, extra, 15, {112, 15}, palette::kMuted);
  PressLight(item, 21);
  item->setEnabled(enabled && card.id >= 0);
  return item;
}

MenuItemLabel* MakePanelButton(Node* parent, const std::string& text, Vec2 center, float width,
                              Color4B color, const std::function<void()>& action) {
  auto item = AddItem(parent, GameLabel(text, 18, false), center, action);
  StylePanelButton(item, width, color);
  return item;
}

void SetButtonText(MenuItemLabel* button, const std::string& text) {
  // MenuItemLabel::setString 会按文本重算点击区。只更新内层 Label，保持按钮大小和中心。
  static_cast<Label*>(button->getLabel())->setString(text);
}

// 在同一个玻璃底板上换色，保留按钮的按压、光斑和文字绘制顺序。
void SetPanelButtonSelected(MenuItemLabel* button, bool selected) {
  auto panel = button->getChildByName("panel");
  auto fill = panel->getChildByName("fill");
  const auto color = selected ? palette::kPrimary : palette::kSecondary;
  fill->setColor(Color3B(color));
  fill->setOpacity(color.a);
  if (auto rim = panel->getChildByName("rim")) rim->setVisible(!selected);
  auto label = static_cast<Label*>(button->getLabel());
  label->setTextColor(selected ? palette::kInk : Color4B(palette::kText));
}

}  // uiutil 命名空间
