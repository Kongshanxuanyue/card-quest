#pragma once

#include "Shop.h"

namespace core {

inline int RestAmount(const RunPlayer& p) {
  return std::min(p.max_hp - p.hp, p.max_hp / 5 + (p.max_hp % 5 != 0));
}

enum class EventKind { kBridge, kBooks, kWell };
enum class EventAction { kLeave, kRing, kHeal, kBuy, kRemove, kCollect, kCopy };

struct EventOffer {
  EventKind kind = EventKind::kBridge;
  std::vector<int> cards;

  // 每三次事件洗一次牌。同一事件中的职业牌另外抽取，不改变事件顺序。
  static EventOffer Open(CharacterId role, unsigned seed, unsigned count, int node) {
    EventKind order[] = {EventKind::kBridge, EventKind::kBooks, EventKind::kWell};
    std::seed_seq salt{seed, 0x45564eu, count / 3};
    std::mt19937 rng(salt);
    std::shuffle(order, order + 3, rng);
    EventOffer offer;
    offer.kind = order[count % 3];
    if (offer.kind == EventKind::kBooks) {
      offer.cards = RewardCardIds(role);
      auto& pool = offer.cards;
      std::sort(pool.begin(), pool.end());
      pool.erase(std::unique(pool.begin(), pool.end()), pool.end());
      std::seed_seq card_seed{seed, 0x424f4fu, static_cast<unsigned>(node)};
      rng.seed(card_seed);
      std::shuffle(pool.begin(), pool.end(), rng);
      if (pool.size() > 2) pool.resize(2);
    }
    return offer;
  }

  // 买牌目标是候选下标，移除和复制目标是当前牌组下标。
  std::vector<int> Targets(const RunPlayer& p, EventAction action) const {
    std::vector<int> result;
    if (action == EventAction::kBuy && kind == EventKind::kBooks) {
      for (int i = 0; i < static_cast<int>(cards.size()); ++i) result.push_back(i);
    } else if ((action == EventAction::kRemove && kind == EventKind::kBooks) ||
               (action == EventAction::kCopy && kind == EventKind::kWell)) {
      const auto& basic = GetCharacter(p.id).deck;
      for (int i = 0; i < static_cast<int>(p.deck.size()); ++i) {
        if (std::find(basic.begin(), basic.end(), p.deck[i]) == basic.end()) continue;
        if (action == EventAction::kRemove && !ShopStock::CanRemove(p.deck, i)) continue;
        result.push_back(i);
      }
    }
    return result;
  }

  std::string Blocked(const RunPlayer& p, EventAction action) const {
    using A = EventAction;
    if (action == A::kLeave) return {};
    if (kind == EventKind::kBridge) {
      if (action == A::kRing) return p.hp <= 5 ? "生命不足，至少保留 1 点" : "";
      if (action == A::kHeal) {
        if (p.hp >= p.max_hp) return "生命已满";
        return p.coins < 20 ? "铜钱不足" : "";
      }
    }
    if (kind == EventKind::kBooks) {
      if (action == A::kBuy) {
        if (p.coins < 25) return "铜钱不足";
        return cards.empty() ? "没有可选职业牌" : "";
      }
      if (action == A::kRemove) {
        if (p.hp <= 4) return "生命不足，至少保留 1 点";
        return Targets(p, action).empty() ? "没有可安全移除的基础牌" : "";
      }
    }
    if (kind == EventKind::kWell) {
      if (action == A::kCollect) return {};
      if (action == A::kCopy) return Targets(p, action).empty() ? "没有可复制的基础牌" : "";
    }
    return "无效选项";
  }

  bool Apply(RunPlayer& p, EventAction action, int target) const {
    using A = EventAction;
    if (!Blocked(p, action).empty()) return false;
    if (action == A::kBuy || action == A::kRemove || action == A::kCopy) {
      const auto valid = Targets(p, action);
      if (std::find(valid.begin(), valid.end(), target) == valid.end()) return false;
    } else if (target != -1) {
      return false;
    }
    switch (action) {
      case A::kLeave: break;
      case A::kRing: p.hp -= 5; p.coins += 35; break;
      case A::kHeal: p.coins -= 20; p.hp += std::min(8, p.max_hp - p.hp); break;
      case A::kBuy: p.deck.push_back(cards[target]); p.coins -= 25; break;
      case A::kRemove: p.deck.erase(p.deck.begin() + target); p.hp -= 4; break;
      case A::kCollect: p.coins += 15; break;
      case A::kCopy: p.deck.push_back(p.deck[target]); break;
    }
    return true;
  }
};
}  // namespace core
