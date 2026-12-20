#include "SceneUtil.h"

#include <algorithm>
#include <map>
#include "ui/UIScale9Sprite.h"
#ifdef _WIN32
#include <windows.h>
#endif

#include "GamePalette.h"
#include "SceneUtilInternal.h"
#include "content/Content.h"
#include "content/ContentInternal.h"
#include "world/ShopScene.h"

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

// 九宫格拉伸中段，保留圆角。
Node* Skin(const char* path, Size size, float radius) {
  auto sprite = ui::Scale9Sprite::create(Rect(26, 26, 12, 12), path);
  if (!sprite) return Node::create();
  const float scale = radius / 24.f;
  sprite->setContentSize(Size(size.width / scale, size.height / scale));
  sprite->setScale(scale);
  return sprite;
}

// 缩小图标时用多级纹理抗锯齿，每张方图只生成一次。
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

void ClipArt(Node* parent, Sprite* art, Size size, Vec2 center, float radius) {
  auto clip = ClippingNode::create(Skin("ui/round.png", size, radius));
  clip->setAlphaThreshold(.45f);
  clip->setContentSize(size);
  clip->setPosition(center);
  clip->setCascadeColorEnabled(true);
  parent->addChild(clip);
  clip->addChild(art);
}

// 战斗面板只传入显示名，按已有的敌人头像资源反查共享敌人表建立索引。
std::map<std::string, std::string> PortraitIds() {
  std::map<std::string, std::string> ids;
  ids[core::CharacterName(core::CharacterId::kWarrior)] = "warden";
  ids[core::CharacterName(core::CharacterId::kPoisoner)] = "herbalist";
  for (const char* id : {"slime", "thief", "lantern", "watchman", "rust_doll", "silent_actor",
                         "chain_beast", "bronze_guard", "bell_envoy", "jailer", "mirror", "bell_lord"}) {
    const auto& enemy = core::GetEnemy(id);
    if (!enemy.name.empty()) ids[enemy.name] = id;
  }
  return ids;
}

void Portrait(Node* parent, const std::string& name, float edge, Vec2 center) {
  static const auto ids = PortraitIds();
  const auto it = ids.find(name);
  const std::string id = it == ids.end() ? "crest" : it->second;
  auto art = Sprite::create("ui/" + id + ".jpg");
  if (!art) return;
  SmoothArt(art);
  art->setFlippedX(id == "slime" || id == "thief");
  art->setScale(edge / art->getContentSize().width);
  ClipArt(parent, art, {edge, edge}, center, edge * .13f);
}

// 血条和文字都用所在状态栏的边界定位。
constexpr float kPortraitSpace = 102;
Node* FindHud(Node* parent, Vec2 point) {
  for (const auto* name : {"hero-hud", "enemy-hud"}) {
    auto hud = parent->getChildByName(name);
    if (hud && hud->getBoundingBox().containsPoint(point)) return hud;
  }
  return nullptr;
}

constexpr int kPressAction = 25;

// 普通按钮按压回弹，卡牌悬停放大。两种动画都由控件自己复位。
class PressItem final : public MenuItemLabel {
 public:
  CREATE_FUNC(PressItem);

  // 卡牌从底边向上放大，给上方的结束回合、翻页按钮留出间隔。
  void EnableCardHover() {
    const auto size = getContentSize();
    setAnchorPoint(Vec2::ANCHOR_MIDDLE_BOTTOM);
    setPositionY(getPositionY() - size.height / 2);
    outline_ = Skin("ui/round.png", {size.width + 6, size.height + 6}, 24);
    outline_->setPosition(size / 2);
    outline_->setVisible(false);
    addChild(outline_);

    // 队友出牌会重建手牌。记住鼠标的场景坐标，新牌排好后重新命中一次。
    static Vec2 cursor(-1, -1);
    auto refresh = [this, size] {
      SetHover(Rect(0, 0, size.width, size.height).containsPoint(convertToNodeSpace(cursor)));
    };
    auto mouse = EventListenerMouse::create();
    mouse->onMouseMove = [refresh](EventMouse* e) {
      cursor.set(e->getCursorX(), e->getCursorY());
      refresh();
    };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(mouse, this);
    if (isRunning()) scheduleOnce([refresh](float) { refresh(); }, 0, "card-hover");
    else cursor.set(-1, -1);  // 初次进入场景，不沿用上一场的鼠标位置。
  }

  void selected() override {
    if (!isEnabled()) return;
    MenuItem::selected();
    if (auto light = getChildByName("light")) light->setVisible(true);
    if (!outline_) Zoom(.96f, .09f);
  }

  void unselected() override {
    MenuItem::unselected();
    if (auto light = getChildByName("light")) light->setVisible(false);
    if (!outline_) Zoom(1, .22f);
  }

  void activate() override { MenuItem::activate(); }

  void onExit() override {
    if (auto glint = getChildByName("glint")) glint->setVisible(false);
    if (outline_) outline_->setVisible(false);
    stopActionByTag(kPressAction);
    setScale(1);
    MenuItemLabel::onExit();
  }

 private:
  // 只替换缩放动画，入场时的位置动画继续播放。
  void Zoom(float scale, float seconds) {
    stopActionByTag(kPressAction);
    if (!MotionEnabled()) {
      setScale(1);
      return;
    }
    auto zoom = ScaleTo::create(seconds, scale);
    ActionInterval* action = nullptr;
    if (!outline_ && scale == 1) action = EaseBackOut::create(zoom);
    else action = EaseSineOut::create(zoom);
    action->setTag(kPressAction);
    runAction(action);
  }

  void SetHover(bool inside) {
    if (outline_->isVisible() == inside) return;
    outline_->setVisible(inside);
    // 能量不足的牌只显示灰边。
    if (inside) outline_->setColor(isEnabled() ? Color3B(palette::kPrimary) : palette::kMuted);
    if (isEnabled()) Zoom(inside ? 1.034f : 1.f, .10f);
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

// 光斑跟随鼠标，移动范围限制在按钮内。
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
    if (!inside) return;
    const float x = clampf(p.x, width / 2, size.width - width / 2);
    light->setPosition(x, clampf(p.y, 19.f, size.height - 19.f));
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

// 同一组选项共用一个菜单，单独的按钮自建菜单。
PressItem* AddItem(Node* parent, Label* label, const Vec2& position,
                   const std::function<void()>& on_click) {
  auto item = PressItem::create();
  item->initWithLabel(label, [on_click](Ref*) { if (on_click) on_click(); });
  auto menu = dynamic_cast<Menu*>(parent);
  if (!menu) {
    menu = Menu::create();
    menu->setPosition(Vec2::ZERO);
    parent->addChild(menu);
  }
  menu->addChild(item);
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

// 地图负责节点、图例和选路。背景不显示具体敌人。
void DecorateMap(Node* root) {
  root->setName("map-root");
  Belfry(root, {480, 320}, 1, 70);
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
  // 雾市和事件选牌先画标题再画说明，只有说明行使用卡表，读完即清除标记。
  auto shop_card = parent->getChildByName("shop-card");
  const bool shop_detail = shop_card && (color == palette::kText || color == palette::kMuted);
  auto event_card = shop_detail ? nullptr : parent->getChildByName("event-card");
  const bool event_detail = event_card && color == palette::kCyan;
  const auto shown = shop_detail ? core::CardEffectText(core::GetCard(shop_card->getTag()))
                   : event_detail ? core::CardEffectText(core::GetCard(event_card->getTag()))
                   : text;
  auto label = GameLabel(shown, size, size >= 28);
  if (shop_detail) shop_card->setName("");
  if (event_detail) {
    event_card->setName("");
    label->setDimensions(186, 54);
    label->setAlignment(TextHAlignment::CENTER, TextVAlignment::CENTER);
    label->setOverflow(Label::Overflow::SHRINK);
  }
  label->setTextColor(Color4B(color));
  label->setPosition(position);
  // 战斗顶部中间分两行，上面是重连提示，下面是队友状态或操作反馈。
  if (parent->getChildByName("battle-shade") && position.y > 574 &&
      position.x > 270 && position.x < 690) {
    label->setPositionY(590);
  }
  if (auto hud = FindHud(parent, position)) {
    const auto box = hud->getBoundingBox();
    // 状态行由战斗场景居中排版，只有左上角名称需要给头像让位。
    if (position.x < box.getMinX() + kPortraitSpace && position.y > box.getMidY()) {
      label->setPositionX(position.x + kPortraitSpace);
      Portrait(parent, text, 96, {box.getMinX() + 58, box.getMidY()});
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
  auto* scene = parent->getScene();
  if (dynamic_cast<core::ShopScene*>(scene)) {
    if (const auto* card = core::FindShopCard(text)) {
      label->setName("shop-card");
      label->setTag(card->id);
    }
  } else if (dynamic_cast<core::RoomScene*>(scene) && text.find(" · ") != std::string::npos) {
    if (const auto* card = core::FindShopCard(text)) {
      label->setName("event-card");
      label->setTag(card->id);
    }
  }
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
  if (size.equals({960, 640}) && color == Color4B(12, 24, 41, 255)) {
    Belfry(parent, center);
    panel->setName("battle-shade");
    panel->setOpacity(180);
  } else if (auto hud = FindHud(parent, center)) {
    // 血槽和剩余血量共用左边距，按同一比例给头像让位。
    const auto box = hud->getBoundingBox();
    const float margin = panel->getPositionX() - box.getMinX();
    const float full = box.size.width - 2 * margin;
    if (full > kPortraitSpace) {
      panel->setPositionX(panel->getPositionX() + kPortraitSpace);
      panel->setContentSize({size.width * (full - kPortraitSpace) / full, size.height});
    }
  } else if (auto shade = parent->getChildByName("battle-shade")) {
    Surface(parent, size, center, {18, 34, 48, 230}, 21, true);
    panel->setOpacity(0);
    // 左右两栏分别显示角色和敌人，跨过中线的战斗日志不显示头像。
    const float middle = shade->getBoundingBox().getMidX();
    if (center.x + size.width / 2 <= middle) panel->setName("hero-hud");
    if (center.x - size.width / 2 >= middle) panel->setName("enemy-hud");
  }
  parent->addChild(panel);
  return panel;
}

MenuItemLabel* MakeButton(Node* parent, const std::string& text, const Vec2& position,
                          const std::function<void()>& on_click, int size) {
  auto label = GameLabel(text, size, size >= 28);
  const auto bounds = label->getContentSize();
  const bool primary = size >= 22;
  auto action = on_click;
  if (primary && parent->getChildByName("hero-hud")) {
    // 换回合会重建按钮，防双击计时放在场景上，只拦截同名主按钮。
    const auto key = "button-" + text;
    action = [parent, key, on_click] {
      if (parent->isScheduled(key)) return;
      parent->scheduleOnce([](float) {}, .24f, key);
      if (on_click) on_click();
    };
  }
  auto item = AddItem(parent, label, position, action);
  if (!dynamic_cast<Scene*>(parent)) {
    item->setContentSize({bounds.width + 32, std::max(44.f, bounds.height + 12)});
    label->setAnchorPoint(Vec2::ANCHOR_MIDDLE);
    label->setPosition(item->getContentSize() / 2);
    PressLight(item, 18);
    return item;
  }

  const float width = std::max(size >= 20 ? 196.f : 140.f, bounds.width + 36);
  StylePanelButton(item, width, primary ? palette::kPrimary : palette::kSecondary);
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
  auto item = AddItem(parent, title, position, on_click);
  item->setContentSize({224, 344});
  item->setDisabledColor(on_click ? Color3B(161, 169, 181) : Color3B::WHITE);

  // 先画外框再铺卡底，只露出边缘。图鉴中的静态预览不接收悬停。
  if (on_click) item->EnableCardHover();
  Surface(item, {224, 344}, {112, 172}, palette::kPanel, 21, true);

  // 留出同样宽的画幅。需要附加说明时，裁去少量上下边缘，给最下行让位。
  const float height = extra.empty() ? 196 : 174;
  RoundedArt(item, core::CardArtPath(card_id), {204, height}, {112, 283 - height / 2}, 13, card_id == 15);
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
