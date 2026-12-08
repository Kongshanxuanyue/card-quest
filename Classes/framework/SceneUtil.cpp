#include "SceneUtil.h"
#include "SceneUtilInternal.h"

#include <algorithm>

#include "content/Content.h"
#include "content/ContentInternal.h"

namespace uiutil {
using namespace cocos2d;
namespace {

// Menu 负责监听触摸事件。
// 把菜单放在父节点原点，按钮位置就可以直接使用父节点坐标。
MenuItemLabel* AddItem(Node* parent, Label* label, const Vec2& position,
                       const std::function<void()>& on_click) {
  auto item = MenuItemLabel::create(label, [on_click](Ref*) {
    if (on_click) on_click();
  });
  auto menu = Menu::createWithItem(item);
  menu->setPosition(Vec2::ZERO);
  parent->addChild(menu);
  item->setPosition(position);
  return item;
}

}  // 匿名命名空间

Label* MakeLabel(Node* parent, const std::string& text, int size,
                 const Vec2& position, const Color3B& color) {
  auto label = Label::createWithSystemFont(text, kFont, size);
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
  auto label = Label::createWithSystemFont(text, kFont, size);
  auto item = AddItem(parent, label, position, on_click);
  // 文字四周各留出水平 16、垂直 9 的点击余量，短按钮也容易点中。
  const auto bounds = label->getContentSize();
  item->setContentSize({bounds.width + 32, bounds.height + 18});
  label->setPosition(16, 9);
  return item;
}

MenuItemLabel* MakeBigCardButton(Node* parent, int card_id, const Vec2& position,
                                 const std::function<void()>& on_click,
                                 bool enabled, const std::string& extra) {
  const auto& card = core::GetCard(card_id);
  const Color3B ink(43, 36, 32);
  const Color3B accent = card.type == core::CardType::kSkill
      ? Color3B(44, 85, 80) : Color3B(141, 53, 35);
  auto title = Label::createWithSystemFont(card.name, "SimSun", 33);
  // 用整张卡作为一个按钮。卡图、费用和说明都放在按钮内部，点击任一处都会选中同一张牌。
  auto item = AddItem(parent, title, position, on_click);
  item->setContentSize({224, 344});
  item->setDisabledColor({223, 219, 211});

  MakePanel(item, {224, 344}, {112, 172}, {239, 222, 187, 255});
  auto art_path = "cards/" + std::to_string(card_id) + ".jpg";
  if (FileUtils::getInstance()->isFileExist(art_path)) {
    auto art = Sprite::create(art_path);
    if (art) {
      // 从原图中央裁出正方形，再等比缩放，避免卡图变形。
      const auto size = art->getContentSize();
      const float edge = std::min(size.width, size.height);
      art->setTextureRect({(size.width - edge) / 2, (size.height - edge) / 2, edge, edge});
      art->setScale((extra.empty() ? 204 : 186) / edge);
      art->setPosition(112, extra.empty() ? 178 : 195);
      item->addChild(art);
    }
  }
  title->setLocalZOrder(3);
  title->setAnchorPoint(Vec2::ANCHOR_MIDDLE_LEFT);
  title->setPosition(13, 311);
  title->setTextColor(Color4B(ink));
  MakePanel(item, {44, 41}, {190, 312}, Color4B(accent));
  MakeLabel(item, std::to_string(card.cost) + "费", 19, {190, 312}, {255, 236, 201});
  auto type = MakeLabel(item, card.type == core::CardType::kAttack ? "攻击" : "技能",
                        14, {13, extra.empty() ? 59.f : 84.f}, accent);
  type->setAnchorPoint(Vec2::ANCHOR_MIDDLE_LEFT);
  auto effect = MakeLabel(item, core::CardEffectText(card), 17, {13, extra.empty() ? 29.0f : 52.0f}, ink);
  effect->setDimensions(198, 42);
  effect->setAlignment(TextHAlignment::LEFT, TextVAlignment::CENTER);
  effect->setAnchorPoint(Vec2::ANCHOR_MIDDLE_LEFT);
  if (!extra.empty()) MakeLabel(item, extra, 15, {112, 15}, ink);
  item->setEnabled(enabled && card.id >= 0);
  return item;
}

MenuItemLabel* MakePanelButton(Node* parent, const std::string& text, Vec2 center, float width,
                              Color4B color, const std::function<void()>& action) {
  // 彩色底板和点击区域共用尺寸与中心点，保证按钮边缘看得见的地方也能点。
  const Size size(width, 48);
  MakePanel(parent, size, center, color);
  auto item = MakeButton(parent, text, center, action, 20);
  item->setContentSize(size);
  auto label = item->getLabel();
  label->setAnchorPoint(Vec2::ANCHOR_MIDDLE);
  label->setPosition(width / 2, size.height / 2);
  return item;
}

}  // uiutil 命名空间
