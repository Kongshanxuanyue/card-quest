#pragma once

#include <set>

#include "EventOffer.h"
#include "MapSymbols.h"
#include "RoomScene.h"

namespace core {

class EventScene final : public RoomScene {
 public:
  CREATE_FUNC(EventScene);

 private:
  using A = EventAction;
  // [C集成-07] C（刘建韬）：事件读写统一取当前席位的玩家。
  const RunPlayer& Player() const { return run_->players()[seat_]; }

  void Header(const std::string& title) {
    page_->removeAllChildren();
    const auto& p = Player();
    uiutil::MakeTitle(page_, title, 33, {158, 581}, palette::kText);
    uiutil::MakeLabel(page_, trial_ ? "预览 · 不影响本局" : "第 " +
        std::to_string(run_->floor() + 1) + " 层", 18, {399, 581}, palette::kMuted);
    uiutil::MakeLabel(page_, "生命 " + std::to_string(p.hp) + "/" + std::to_string(p.max_hp) +
        "    铜钱 " + std::to_string(p.coins) + "    牌组 " + std::to_string(p.deck.size()),
        20, {721, 581}, palette::kOrange);
  }

  void Rest() {
    Header("灯下歇脚");
    const auto& p = Player();
    const int gain = RestAmount(p);
    uiutil::Surface(page_, {616, 397}, {480, 317}, palette::kPanel, 20, true);
    map_symbols::Draw(page_, {480, 437}, room::kRest, 2.2f);
    uiutil::MakeTitle(page_, gain ? "炉火正暖，歇一歇吧。" : "精神饱满，可以出发了。",
                      29, {480, 346}, palette::kText);
    uiutil::MakeLabel(page_, gain ? "恢复 " + std::to_string(gain) + " 点生命    " +
        std::to_string(p.hp) + " → " + std::to_string(p.hp + gain) : "生命已满",
        23, {480, 279}, palette::kCyan);
    Button(gain ? "休息并继续" : "直接离开", 480, 190, 252, true, [this] {
      if (run_->ConfirmRest(ticket_, seat_)) ReturnToMap();
    });
  }

  void Option(A action, float x, const std::string& name, const std::string& terms) {
    const auto why = run_->event_offer(ticket_, seat_)->Blocked(Player(), action);
    uiutil::Surface(page_, {395, 211}, {x, 290}, palette::kPanel, 18, true);
    uiutil::MakeLabel(page_, terms, 21, {x, 343}, palette::kText);
    uiutil::MakeLabel(page_, why.empty() ? (action == A::kBuy || action == A::kRemove ||
        action == A::kCopy ? "先选牌，再确认" : "确认后生效") : why,
        17, {x, 298}, why.empty() ? palette::kMuted : palette::kOrange);
    Button(name, x, 235, 240, why.empty(), [this, action] {
      if (action == A::kBuy || action == A::kRemove || action == A::kCopy)
        Cards(action, 0);
      else Confirm(action, -1);
    });
  }

  void ShowRoom() override {
    if (run_->room_ticket() != ticket_) return;
    if (run_->current_node_type() == room::kRest) return Rest();
    const auto* offer = run_->event_offer(ticket_, seat_);
    if (!offer) return;
    std::string line;
    switch (offer->kind) {
      case EventKind::kBridge:
        Header("断桥铜铃");
        line = "断桥边的铜铃随风轻响，守桥人向你递来一碗热汤。";
        Option(A::kRing, 266, "攀桥取铃", "失去 5 生命，获得 35 铜钱");
        Option(A::kHeal, 694, "喝下热汤", "支付 20 铜钱，最多恢复 8 生命");
        break;
      case EventKind::kBooks:
        Header("旧书摊");
        line = "摊主摊开两册残卷，也愿替你撕去一页旧招。";
        Option(A::kBuy, 266, "挑选残卷", "支付 25 铜钱，获得一张职业牌");
        Option(A::kRemove, 694, "忘却旧招", "失去 4 生命，移除一张基础牌");
        break;
      case EventKind::kWell:
        Header("井中月");
        line = "井底映着月亮，水面浮起一枚铜钱和一张熟悉的牌。";
        Option(A::kCollect, 266, "捞取铜钱", "获得 15 铜钱");
        Option(A::kCopy, 694, "拾起倒影", "复制一张基础牌加入牌组");
        break;
    }
    map_symbols::Draw(page_, {480, 507}, room::kEvent, 1.55f);
    uiutil::MakeLabel(page_, line, 22, {480, 442}, palette::kText);
    Button("免费离开", 480, 100, 218, true, [this] {
      if (run_->CompleteEvent(ticket_, seat_)) ReturnToMap();
    });
  }

  void Cards(A action, int start) {
    const auto* offer = run_->event_offer(ticket_, seat_);
    if (!offer) return;
    Header(action == A::kBuy ? "选择职业牌" : action == A::kCopy ? "选择复制目标" : "选择移除目标");
    const auto& ids = action == A::kBuy ? offer->cards : Player().deck;
    // 同一 ID 的牌效果相同，只展示一次，确认时仍传入真实下标。
    std::set<int> shown;
    std::vector<int> targets;
    for (int index : offer->Targets(Player(), action)) {
      if (shown.insert(ids[index]).second) targets.push_back(index);
    }
    const int count = static_cast<int>(targets.size());
    for (int i = start; i < count && i < start + 4; ++i) {
      const int target = targets[i];
      const auto& c = GetCard(ids[target]);
      const float x = 480 + (i - start - (std::min(count - start, 4) - 1) * .5f) * 227;
      uiutil::Surface(page_, {212, 354}, {x, 330}, palette::kPanel, 18, true);
      uiutil::RoundedArt(page_, "cards/" + std::to_string(c.id) + ".jpg", {186, 136}, {x, 426}, 12);
      uiutil::MakeTitle(page_, c.name + " · " + std::to_string(c.cost) + " 费",
                        22, {x, 326}, palette::kText);
      uiutil::MakeLabel(page_, Effects(c), 17, {x, 277}, palette::kCyan);
      const auto& deck = Player().deck;
      const auto owned = std::count(deck.begin(), deck.end(), c.id);
      Button("选择 · 已有 " + std::to_string(owned) + " 张", x, 202, 172, true,
             [this, action, target] { Confirm(action, target); });
    }
    if (count > 4) {
      Button("上一页", 220, 78, 150, start > 0, [this, action, start] { Cards(action, start - 4); });
      Button("下一页", 740, 78, 150, start + 4 < count, [this, action, start] { Cards(action, start + 4); });
    }
    Button("取消", 480, 78, 170, true, [this] { ShowRoom(); });
  }

  void Confirm(A action, int target) {
    const auto* offer = run_->event_offer(ticket_, seat_);
    if (!offer) return;
    const auto& before = Player();
    auto after = before;
    const bool applied = offer->Apply(after, action, target);
    if (!applied) return ShowRoom();
    Header("确认选择");
    std::string title = "确认后进入下一层";
    if (target >= 0) {
      const int id = action == A::kBuy ? offer->cards[target] : before.deck[target];
      title = std::string(action == A::kRemove ? "移除" : action == A::kCopy ? "复制" : "获得") +
          "「" + GetCard(id).name + "」";
    }
    uiutil::Surface(page_, {700, 356}, {480, 326}, palette::kPanel, 20, true);
    uiutil::MakeTitle(page_, title, 30, {480, 427}, palette::kText);
    const auto change = [](int a, int b) {
      return std::to_string(a) + (a == b ? "" : " → " + std::to_string(b));
    };
    uiutil::MakeLabel(page_, "生命 " + change(before.hp, after.hp) + "     铜钱 " +
        change(before.coins, after.coins) + "     牌组 " +
        change(static_cast<int>(before.deck.size()), static_cast<int>(after.deck.size())),
        22, {480, 337}, palette::kCyan);
    Button("取消", 357, 225, 190, true, [this] { ShowRoom(); });
    Button("确认并继续", 603, 225, 190, true, [this, action, target] {
      if (run_->ResolveEvent(ticket_, action, target, seat_)) ReturnToMap();
    });
  }
};
}  // namespace core
