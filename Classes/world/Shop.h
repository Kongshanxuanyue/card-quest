#pragma once

#include <algorithm>
#include <random>

#include "RunInternal.h"
#include "content/Content.h"

namespace core {

struct ShopItem {
  int card;
  std::string relic;
  int price;
  bool sold = false;
};

struct ShopStock {
  std::vector<ShopItem> items;
  int removal_price = 0;
  bool removal_used = false;

  static ShopStock Open(const RunPlayer& player, unsigned seed, int node) {
    ShopStock shop;
    std::seed_seq salt{seed, 0x53484f50u, static_cast<unsigned>(node)};
    std::mt19937 random(salt);
    auto pool = RewardCardIds(player.id);
    std::sort(pool.begin(), pool.end());
    pool.erase(std::unique(pool.begin(), pool.end()), pool.end());
    std::shuffle(pool.begin(), pool.end(), random);
    // 内容表没有稀有度字段，以职业初始牌组区分普通与进阶，避免受本局删牌影响。
    const auto& starter = GetCharacter(player.id).deck;
    for (int id : pool) {
      if (id <= 0 || GetCard(id).id != id) continue;
      const bool basic = std::find(starter.begin(), starter.end(), id) != starter.end();
      shop.items.push_back({id, "", basic ? 35 : 55});
      if (shop.items.size() == 3) break;
    }
    auto relics = PreviewPayout(player, room::kElite).relic_ids;
    if (!relics.empty()) {
      std::shuffle(relics.begin(), relics.end(), random);
      shop.items.push_back({0, relics.front(), 80});
    }
    shop.removal_price = 50 + 15 * player.shop_removals;
    return shop;
  }

  bool Buy(RunPlayer& player, int index) {
    if (index < 0 || static_cast<size_t>(index) >= items.size()) return false;
    auto& item = items[index];
    if (item.sold || player.coins < item.price) return false;
    if (item.card) {
      player.deck.push_back(item.card);
    } else {
      if (std::find(player.relics.begin(), player.relics.end(), item.relic) !=
          player.relics.end()) return false;
      player.relics.push_back(item.relic);
    }
    player.coins -= item.price;
    item.sold = true;
    return true;
  }

  static bool CanRemove(const std::vector<int>& deck, int index) {
    if (deck.size() <= 5 || index < 0 || static_cast<size_t>(index) >= deck.size()) return false;
    for (size_t i = 0; i < deck.size(); ++i) {
      if (i == static_cast<size_t>(index)) continue;
      const auto& card = GetCard(deck[i]);
      if ((card.damage > 0 && card.hits > 0) || card.poison > 0) return true;
    }
    return false;
  }

  bool Remove(RunPlayer& player, int index) {
    if (removal_used || player.coins < removal_price || !CanRemove(player.deck, index))
      return false;
    player.deck.erase(player.deck.begin() + index);
    player.coins -= removal_price;
    ++player.shop_removals;
    removal_used = true;
    return true;
  }
};
}  // namespace core
