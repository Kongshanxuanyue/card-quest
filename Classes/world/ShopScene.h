#pragma once

#include "Shop.h"
#include "framework/GamePalette.h"
#include "framework/SceneUtil.h"
#include "framework/SceneUtilInternal.h"

namespace core {

// 库存和交易由 Run 管理，翻页、取消和重绘均不改变本局。
class ShopScene final : public cocos2d::Scene {
 public:
  CREATE_FUNC(ShopScene);

  void Setup(Run& run, bool trial, const std::function<void()>& back) {
    run_ = &run;
    ticket_ = run.room_ticket();
    trial_ = trial;
    back_ = back;
    auto director = cocos2d::Director::getInstance();
    const auto size = director->getVisibleSize();
    auto root = cocos2d::Node::create();
    root->setContentSize({960, 640});
    root->setAnchorPoint({.5f, .5f});
    root->setScale(std::min(size.width / 960, size.height / 640));
    root->setPosition(director->getVisibleOrigin() + cocos2d::Vec2(size.width / 2, size.height / 2));
    addChild(root);
    uiutil::PageGround(root);
    page_ = cocos2d::Node::create();
    root->addChild(page_);
    Shelf();
  }

 private:
  Run* run_ = nullptr;
  Run::RoomTicket ticket_ = 0;
  bool trial_ = false;
  cocos2d::Node* page_ = nullptr;
  std::function<void()> back_;

  static std::string Effects(const CardDef& c) {
    std::string s;
    if (c.damage) s += "伤害 " + std::to_string(c.damage);
    if (c.hits > 1) s += "×" + std::to_string(c.hits);
    if (c.block) s += " 护盾 " + std::to_string(c.block);
    if (c.draw) s += " 抽牌 " + std::to_string(c.draw);
    if (c.poison) s += " 中毒 " + std::to_string(c.poison);
    if (c.consume_poison) s += " 引爆中毒";
    return s;
  }

  void Header(const std::string& title) {
    page_->removeAllChildren();
    uiutil::MakeTitle(page_, title, 34, {125, 586}, palette::kText);
    const auto& p = run_->players().front();
    uiutil::MakeLabel(page_, trial_ ? "试用钱包 · 不影响本局" : "第 " +
        std::to_string(run_->floor() + 1) + " 层", 19, {455, 586}, palette::kMuted);
    uiutil::MakeLabel(page_, "铜钱 " + std::to_string(p.coins) + "    牌组 " +
        std::to_string(p.deck.size()), 22, {800, 586}, palette::kOrange);
  }

  void Button(const std::string& label, float x, float y, float width, bool enabled,
              const std::function<void()>& action) {
    auto b = uiutil::MakePanelButton(page_, label, {x, y}, width,
        enabled ? palette::kPrimary : palette::kSecondary, action);
    b->setEnabled(enabled);
  }

  void Shelf(const std::string& notice = "") {
    const auto* stock = run_->shop(ticket_);
    if (!stock) return;
    Header("雾 市");
    const auto& p = run_->players().front();
    const int n = static_cast<int>(stock->items.size());
    if (!n) uiutil::MakeLabel(page_, "今日暂无可售商品", 23, {480, 360}, palette::kMuted);
    for (int i = 0; i < n; ++i) {
      const auto& item = stock->items[i];
      const float x = 480.f + (i - (n - 1) * .5f) * 228;
      uiutil::Surface(page_, {214, 336}, {x, 365}, palette::kPanel, 18, true);
      const auto& c = GetCard(item.card);
      const auto& r = GetRelic(item.relic);
      const auto art = item.card ? "cards/" + std::to_string(item.card) + ".jpg"
                                 : "ui/relics/" + item.relic + ".jpg";
      uiutil::RoundedArt(page_, art, {186, 121}, {x, 459}, 12);
      uiutil::MakeTitle(page_, item.card ? c.name : r.name, 25, {x, 374}, palette::kText);
      const auto kind = item.card ? std::string(item.price == 35 ? "普通" : "进阶") +
          " · " + std::to_string(c.cost) + " 费" : "遗物";
      uiutil::MakeLabel(page_, kind, 17, {x, 341}, palette::kCyan);
      uiutil::MakeLeftLabel(page_, item.card ? Effects(c) : r.desc, 17, x - 87, 302,
                            palette::kText, {174, 48});
      const bool afford = p.coins >= item.price;
      const auto text = item.sold ? "已售罄" : std::to_string(item.price) +
          (afford ? " 铜钱" : " · 余额不足");
      Button(text, x, 241, 177, !item.sold && afford, [this, i] { Confirm(i, false); });
    }
    const bool afford = p.coins >= stock->removal_price;
    const auto service = stock->removal_used ? "本店已删牌" :
        "删牌 · " + std::to_string(stock->removal_price) + (afford ? " 铜钱" : " 余额不足");
    Button(service, 172, 102, 244, !stock->removal_used && afford && p.deck.size() > 5,
           [this] { Cards(0); });
    uiutil::MakeLabel(page_, notice.empty() ? (p.deck.size() <= 5 ? "至少保留 5 张牌" :
        "离店后进入下一层") : notice, 19, {494, 102}, palette::kCyan);
    Button("离开雾市", 812, 102, 186, true, [this] {
      if (!run_->LeaveShop(ticket_)) return;
      back_();
      cocos2d::Director::getInstance()->popScene();
    });
  }

  void Cards(int start) {
    if (!run_->shop(ticket_)) return;
    Header("选择删牌");
    const auto& deck = run_->players().front().deck;
    const int count = static_cast<int>(deck.size());
    uiutil::MakeLabel(page_, "至少保留 5 张牌和 1 张可造成伤害的牌", 20, {480, 512}, palette::kMuted);
    for (int i = start; i < count && i < start + 10; ++i) {
      const auto& card = GetCard(deck[i]);
      const int k = i - start;
      const bool ok = ShopStock::CanRemove(deck, i);
      Button(std::to_string(i + 1) + "  " + card.name + (ok ? "" : " · 不可删"),
             k % 2 ? 690 : 270, 450.f - (k / 2) * 74, 376, ok, [this, i] { Confirm(i, true); });
    }
    Button("上一页", 210, 64, 164, start > 0, [this, start] { Cards(start - 10); });
    Button("取消", 480, 64, 164, true, [this] { Shelf(); });
    Button("下一页", 750, 64, 164, start + 10 < count, [this, start] { Cards(start + 10); });
  }

  void Confirm(int index, bool remove) {
    const auto* stock = run_->shop(ticket_);
    if (!stock) return;
    const auto& p = run_->players().front();
    const int price = remove ? stock->removal_price : stock->items[index].price;
    const int card = remove ? p.deck[index] : stock->items[index].card;
    const auto name = card ? GetCard(card).name : GetRelic(stock->items[index].relic).name;
    Header("雾 市");
    uiutil::Surface(page_, {620, 342}, {480, 330}, palette::kPanel, 22, true);
    uiutil::MakeTitle(page_, std::string(remove ? "移除「" : "购买「") + name + "」",
                      30, {480, 435}, palette::kText);
    uiutil::MakeLabel(page_, card ? Effects(GetCard(card)) : GetRelic(stock->items[index].relic).desc,
                      20, {480, 374}, palette::kMuted);
    uiutil::MakeLabel(page_, "支付 " + std::to_string(price) + " 铜钱     余额 " +
        std::to_string(p.coins) + " → " + std::to_string(p.coins - price), 24,
        {480, 311}, palette::kOrange);
    Button("取消", 357, 222, 192, true, [this] { Shelf(); });
    Button(remove ? "确认移除" : "确认购买", 603, 222, 192, true, [this, index, remove] {
      const bool done = remove ? run_->RemoveShopCard(ticket_, index) : run_->BuyShopItem(ticket_, index);
      Shelf(done ? (remove ? "已移除卡牌" : "已购买") : "交易未完成");
    });
  }
};
}  // namespace core
