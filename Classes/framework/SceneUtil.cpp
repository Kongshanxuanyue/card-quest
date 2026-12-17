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
  const char* path = title ? "ui/fonts/SourceHanSerifCN-Bold.otf" :
                             "ui/fonts/SourceHanSansCN-Medium.otf";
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

// 头像和卡图会缩成很小的图标。引擎要求宽高是 2 的幂，每张图只生成一次缩略图。
void SmoothArt(Sprite* art) {
  auto texture = art->getTexture();
  if (!texture || texture->hasMipmaps()) return;
  const int width = texture->getPixelsWide();
  if (width != texture->getPixelsHigh() || width <= 0 || (width & (width - 1))) return;
  texture->generateMipmap();
  Texture2D::TexParams params;
  params.minFilter = backend::SamplerFilter::LINEAR_MIPMAP_LINEAR;
  texture->setTexParameters(params);
}

// 封面与毛玻璃共用圆角裁切，图片的缩放和偏移由调用方决定。
void ClipArt(Node* parent, Sprite* art, Size size, Vec2 center, float radius) {
  auto clip = ClippingNode::create(Skin("ui/round.png", size, radius));
  clip->setAlphaThreshold(.45f);
  clip->setContentSize(size);
  clip->setPosition(center);
  clip->setCascadeColorEnabled(true);
  parent->addChild(clip);
  clip->addChild(art);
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

  // 卡牌从底边向上放大，给上方的结束回合、翻页按钮留出间隔。
  void EnableCardHover() {
    const auto size = getContentSize();
    setAnchorPoint(Vec2::ANCHOR_MIDDLE_BOTTOM);
    setPositionY(getPositionY() - size.height / 2);
    outline_ = Skin("ui/round.png", {size.width + 6, size.height + 6}, 24);
    outline_->setPosition(size / 2);
    outline_->setVisible(false);
    addChild(outline_);

    auto mouse = EventListenerMouse::create();
    mouse->onMouseMove = [this, size](EventMouse* e) {
      // 将鼠标换到卡面坐标，手牌父节点的缩放和位置由引擎换算。
      const auto point = convertToNodeSpace({e->getCursorX(), e->getCursorY()});
      SetHover(Rect(0, 0, size.width, size.height).containsPoint(point));
    };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(mouse, this);
  }

  void selected() override {
    if (!isEnabled()) return;
    MenuItem::selected();
    if (auto light = getChildByName("light")) light->setVisible(true);
    if (outline_) return;  // 按下卡牌只加亮，防止缩小后边缘的点击被取消。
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
    if (outline_) return;
    stopActionByTag(kPressAction);
    if (!MotionEnabled()) { setScale(1); return; }
    auto release = EaseBackOut::create(ScaleTo::create(.22f, 1));
    release->setTag(kPressAction);
    runAction(release);
  }
  void activate() override { MenuItem::activate(); }

  void onExit() override {
    // 离开场景时清除光斑和按压动画，返回时按钮保持原尺寸。
    if (auto glint = getChildByName("glint")) glint->setVisible(false);
    if (outline_) outline_->setVisible(false);
    if (outline_ || getActionByTag(kPressAction)) {
      stopActionByTag(kPressAction);
      setScale(1);
    }
    MenuItemLabel::onExit();
  }

 private:
  void SetHover(bool inside) {
    if (outline_->isVisible() == inside) return;
    if (inside) outline_->setColor(isEnabled() ? Color3B(palette::kPrimary) : palette::kMuted);
    outline_->setVisible(inside);
    // 能量不足的牌只显示灰边。关闭动画时仍以描边指示鼠标位置。
    if (!isEnabled() || !MotionEnabled()) return;
    stopActionByTag(kPressAction);
    auto zoom = EaseSineOut::create(ScaleTo::create(.10f, inside ? 1.034f : 1.f));
    zoom->setTag(kPressAction);
    runAction(zoom);
  }

  Node* outline_ = nullptr;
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
  auto light = Sprite::create("ui/glint.png");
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

// 菜单放在原点，按钮直接使用父节点坐标。
PressItem* AddItem(Node* parent, Label* label, const Vec2& position,
                   const std::function<void()>& on_click) {
  auto action = on_click;
  if (label->getString() == "结束回合") {
    // 换回合时会重建按钮。把短暂的防双击标记挂在战场上，其他手牌仍可立即点击。
    action = [parent, on_click] {
      constexpr int kEndTurnDelay = 1625;
      if (parent->getActionByTag(kEndTurnDelay)) return;
      auto delay = DelayTime::create(.24f);
      delay->setTag(kEndTurnDelay);
      parent->runAction(delay);
      if (on_click) on_click();
    };
  }
  auto item = PressItem::Make(label, action);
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
  auto body = Skin("ui/round.png", size, radius);
  body->setColor(Color3B(color));
  body->setOpacity(color.a);
  group->addChild(body, 0, "fill");
  if (rim) group->addChild(Skin("ui/edge.png", size, radius), 0, "rim");
  return group;
}

// 只为玻璃覆盖的区域使用低分辨率模糊图，实时文字和手牌始终清晰。
void Frost(Node* parent, Size size, Vec2 center, float radius, Vec2 art_center, float art_width) {
  auto art = Sprite::create("ui/belfry-frost.jpg");
  if (art) {
    art->setScale(art_width / art->getContentSize().width);
    art->setPosition(art_center - center);
    ClipArt(parent, art, size, center, radius);
  }
  Surface(parent, size, center, palette::kGlass, radius, true);
}

void RoundedArt(Node* parent, const std::string& path, Size size, Vec2 center, float radius, bool align_top) {
  if (!FileUtils::getInstance()->isFileExist(path)) return;
  auto art = Sprite::create(path);
  if (!art) return;
  SmoothArt(art);
  const auto src = art->getContentSize();
  art->setScale(std::max(size.width / src.width, size.height / src.height));
  // 人物牌缩成横幅时贴齐上沿，优先保留脸部。物品牌取中心。
  if (align_top) art->setPositionY((size.height - src.height * art->getScale()) / 2);
  ClipArt(parent, art, size, center, radius);
}

// 快照和地图使用显示名。只从本地资源表取图，未知名称显示钟塔徽记。
void Portrait(Node* parent, const std::string& name, float edge, Vec2 center) {
  const char* id = "crest";
  if (name == "守钟人") id = "warden";
  else if (name == "雾药师") id = "herbalist";
  else if (name == "史莱姆") id = "slime";
  else if (name == "盗贼") id = "thief";
  else if (name == "镜子") id = "mirror";
  auto art = Sprite::create(std::string("ui/") + id + ".jpg");
  if (!art) return;
  SmoothArt(art);
  art->setFlippedX(name == "史莱姆" || name == "盗贼");
  art->setScale(edge / art->getContentSize().width);
  ClipArt(parent, art, {edge, edge}, center, edge * .13f);
}

void Belfry(Node* parent, Vec2 center, float scale, unsigned char opacity) {
  if (!FileUtils::getInstance()->isFileExist("ui/belfry.jpg")) return;
  auto art = Sprite::create("ui/belfry.jpg");
  if (!art) return;
  const auto size = art->getContentSize();
  art->setScale(scale * std::max(960 / size.width, 640 / size.height));
  art->setPosition(center);
  art->setOpacity(opacity);
  parent->addChild(art);
}

// 头像和文字共用地图节点的中心，不改动选路按钮的点击区域。
void DecorateMap(Node* root) {
  auto icons = Node::create();
  for (auto node : root->getChildren()) {
    if (auto sky = dynamic_cast<LayerGradient*>(node)) Belfry(sky, {480, 320}, 1, 70);
    auto label = dynamic_cast<Label*>(node);
    if (!label) continue;
    const auto& name = label->getString();
    if (name != "史莱姆" && name != "盗贼" && name != "镜子") continue;
    const auto center = label->getPosition();
    label->setPositionX(center.x - 11);
    if (label->getContentSize().width > 50) label->setScale(50 / label->getContentSize().width);
    Portrait(icons, name, 30, center + Vec2(33, 0));
  }
  root->addChild(icons, 0, "map-art");
}

void PageGround(Node* parent) {
  MakePanel(parent, {960, 640}, {480, 320}, palette::kInk);
  if (auto art = Sprite::create("ui/belfry-frost.jpg")) {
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
  // 生命栏与数值标签是同级节点。只移动状态栏左侧两行，右侧数值仍靠右。
  if (auto row = parent->getChildByName(position.x < 480 ? "hero-hud" : "enemy-hud")) {
    const auto box = row->getBoundingBox();
    if (box.containsPoint(position)) {
      if (position.x < box.getMinX() + 50) {
        label->setPositionX(box.getMinX() + 128);
        if (position.y > box.getMidY()) Portrait(parent, text, 96, {box.getMinX() + 58, box.getMidY()});
      } else if (position.x < box.getMidX()) {
        label->setPositionX(box.getMaxX() - 76);
      }
    }
  }
  parent->addChild(label);
  return label;
}

Label* MakeLeftLabel(Node* parent, const std::string& text, int size, float x, float y,
                     const Color3B& color, Size box) {
  auto label = MakeLabel(parent, text, size, {x, y}, color);
  label->setAnchorPoint(Vec2::ANCHOR_MIDDLE_LEFT);
  if (box.width > 0) {
    label->setDimensions(box.width, box.height);
    label->setAlignment(TextHAlignment::LEFT, TextVAlignment::CENTER);
    label->setOverflow(Label::Overflow::SHRINK);
  }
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
  // LayerColor 以左下角定位。
  auto panel = LayerColor::create(color, size.width, size.height);
  panel->setPosition(center - Vec2(size.width / 2, size.height / 2));
  // 战斗层用带描边的状态面板，生命条和头像沿用同一条左边界。
  if (size.equals({960, 640}) && color == Color4B(12, 24, 41, 255)) {
    Belfry(parent, center);
    panel->setName("battle-shade");
    panel->setOpacity(180);
  } else if (parent->getChildByName("battle-shade")) {
    if (size.equals({446, 116}) || size.equals({908, 92})) {
      Surface(parent, size, center, {18, 34, 48, 230}, 21, true);
      panel->setOpacity(0);
      if (size.height == 116) panel->setName(center.x < 480 ? "hero-hud" : "enemy-hud");
    } else if (size.height == 8 && center.y == 515) {
      // 给头像留出 102 像素。前景和底槽同比缩短，残血时仍从左端起算。
      panel->setPositionX(panel->getPositionX() + 102);
      panel->setContentSize({size.width * 292.f / 394.f, size.height});
    }
  }
  parent->addChild(panel);
  return panel;
}

MenuItemLabel* MakeButton(Node* parent, const std::string& text, const Vec2& position,
                          const std::function<void()>& on_click, int size) {
  auto label = GameLabel(text, size, size >= 28);
  auto item = AddItem(parent, label, position, on_click);
  const auto bounds = label->getContentSize();
  // 大厅等独立场景使用玻璃胶囊，宽度随字号和文字增长。列表行内保留轻量文字按钮。
  if (dynamic_cast<Scene*>(parent)) {
    // 投票项由路线序号、敌人和推荐状态组成，在胶囊左侧显示对应头像。
    for (const auto* name : {"史莱姆", "盗贼", "镜子"}) {
      if (text.size() < 5 || text[0] < '1' || text[0] > '3' || text.find(name) == std::string::npos) continue;
      StylePanelButton(item, 330, text.find("已推荐") == std::string::npos ? palette::kSecondary : palette::kPrimary);
      Portrait(item, name, 38, {28, 24});
      label->setPositionX(181);
      return item;
    }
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

void MakeRoleTabs(Node* parent, Vec2 center, float width, core::CharacterId active,
                  const std::function<void(core::CharacterId)>& choose) {
  using namespace palette;
  const float half = width / 2;
  Surface(parent, {2 * width + 8, 48}, center, kPanel, 24, true);
  auto mark = Surface(parent, {width, 40}, center, kSecondary, 20, true);
  for (const auto& role : core::Characters()) {
    const Vec2 pos = center + Vec2(role.id == core::CharacterId::kWarrior ? -half : half, 0);
    if (role.id == active) mark->setPosition(pos);
    auto label = GameLabel(role.name, 18, false);
    auto item = AddItem(parent, label, pos, [mark, pos, id = role.id, choose] {
      mark->stopAllActions();
      if (MotionEnabled()) mark->runAction(EaseSineOut::create(MoveTo::create(.16f, pos)));
      else mark->setPosition(pos);
      choose(id);
    });
    item->setContentSize({width, 44});
    label->setAnchorPoint(Vec2::ANCHOR_MIDDLE);
    label->setPosition(half, 25);
    label->setLocalZOrder(3);
    PressLight(item, 20);
  }
}

MenuItemLabel* MakeBigCardButton(Node* parent, int card_id, const Vec2& position,
                                 const std::function<void()>& on_click,
                                 bool enabled, const std::string& extra) {
  const auto& card = core::GetCard(card_id);
  const Color3B accent = card.type == core::CardType::kSkill
      ? palette::kCyan : palette::kOrange;
  auto title = GameLabel(card.name, 27, true);
  // 整张牌共用一个点击区域。
  auto item = AddItem(parent, title, position, on_click);
  item->setContentSize({224, 344});
  item->setDisabledColor(on_click ? Color3B(161, 169, 181) : Color3B::WHITE);

  // 先画外框再铺卡底，只露出边缘。图鉴中的静态预览不接收悬停。
  if (on_click) item->EnableCardHover();
  Surface(item, {224, 344}, {112, 172}, palette::kPanel, 21, true);

  const auto art_path = core::CardArtPath(card_id);
  // 留出同样宽的画幅。需要附加说明时，裁去少量上下边缘，给最下行让位。
  const float height = extra.empty() ? 196 : 174;
  RoundedArt(item, art_path, {204, height}, {112, 283 - height / 2}, 13, card_id == 15);
  title->setLocalZOrder(3);
  title->setAnchorPoint(Vec2::ANCHOR_MIDDLE_LEFT);
  title->setPosition(13, 311);
  title->setTextColor(Color4B(palette::kText));
  Surface(item, {49, 34}, {187, 313}, Color4B(accent), 17);
  MakeLabel(item, std::to_string(card.cost) + "费", 19, {187, 316}, Color3B(palette::kInk));
  const float type_y = extra.empty() ? 71.f : 93.f;
  MakeLeftLabel(item, card.type == core::CardType::kAttack ? "攻击" : "技能", 15, 13, type_y, accent);
  MakePanel(item, {156, 1}, {132, type_y - 2}, palette::kLine);
  MakeLeftLabel(item, core::CardEffectText(card), 17, 13, type_y - 36, palette::kText, {198, 52});
  if (!extra.empty()) MakeLabel(item, extra, 15, {112, 20}, enabled ? palette::kMuted : palette::kOrange);
  PressLight(item, 21);
  item->setEnabled(enabled && card.id >= 0 && on_click);
  return item;
}

MenuItemLabel* MakePanelButton(Node* parent, const std::string& text, Vec2 center, float width,
                              Color4B color, const std::function<void()>& action) {
  auto item = AddItem(parent, GameLabel(text, 18, false), center, action);
  StylePanelButton(item, width, color);
  return item;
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
