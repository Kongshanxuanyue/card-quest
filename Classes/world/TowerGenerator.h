#pragma once

#include <algorithm>
#include <cstdio>
#include <random>
#include <set>

#include "RunInternal.h"

namespace core {
namespace tower {

using T = NodeType;
constexpr T B = T::kBattle, E = room::kEvent, S = room::kShop;
constexpr T R = room::kRest, X = room::kElite, Z = T::kBoss;

// 取 slots 的前 width 个类型，先确定每层组成，再按分叉情况排列。
struct FloorRule {
  int low, high;
  T slots[4];
};
constexpr FloorRule rules[] = {
    {2, 4, {B,B,B,B}}, {2, 4, {B,E,B,E}}, {2, 4, {B,S,E,B}},
    {2, 4, {B,R,B,S}}, {3, 4, {S,X,B,B}}, {2, 4, {B,E,R,B}},
    {2, 4, {X,B,E,B}}, {2, 4, {E,R,B,E}}, {2, 4, {S,B,E,B}},
    {2, 4, {X,B,R,B}}, {2, 4, {E,S,B,E}}, {2, 4, {X,E,B,E}},
    {2, 4, {B,S,B,B}}, {3, 3, {R,R,S}}, {1, 1, {Z}}
};
constexpr int levels = sizeof(rules) / sizeof(rules[0]);

// 快速模式固定展示路线，同一职业、种子可以重放。来源层只用于规则和敌人池。
inline TowerMap QuickMap() {
  // 每行给出各节点通向下一层的列号。中路依次覆盖六类房间。
  const std::vector<std::vector<int>> exits[] = {
      {{0,1}, {1}, {1,2}},
      {{0}, {0,1,2}, {2}},
      {{0}, {0,1,2}, {2}},
      {{0}, {0,1,2}, {2}},
      {{0,1}, {1,2}, {2}},
      {{0,1}, {1}, {1,2}},
      {{0}, {0}, {0}},
      {{}}
  };
  static_assert(sizeof(exits) / sizeof(exits[0]) == quick_levels, "quick floor count");
  TowerMap map(quick_levels);
  int id = 0;
  for (int f = 0; f < quick_levels; ++f) {
    const auto& rule = rules[quick_sources[f] - 1];
    const int width = static_cast<int>(exits[f].size());
    const int next = id + width;
    for (int col = 0; col < width; ++col) {
      // 来源第九层把商店放在中间，左侧保留普通战。
      const int slot = quick_sources[f] == 9 && col < 2 ? 1 - col : col;
      MapNode n{rule.slots[slot], "", id++, width == 1 ? 1 : col, {}};
      for (int target : exits[f][col]) n.next_ids.push_back(next + target);
      map[f].push_back(std::move(n));
    }
  }
  return map;
}

// 先连同列，再在相邻列之间选一个方向分叉或合流。加宽、收窄时补齐边缘。
inline TowerMap Paths(std::mt19937& rng) {
  TowerMap map(levels);
  int id = 0;
  for (int f = 0; f < levels; ++f) {
    const int prev = f ? static_cast<int>(map[f-1].size()) : 3;
    int low = std::max(rules[f].low, prev - 1);
    int high = std::min(rules[f].high, prev + 1);
    if (f == 1) low = high = prev;  // 起点各有独立的同列出口
    if (f == levels - 1) low = high = 1;
    const int width = std::uniform_int_distribution<int>(low, high)(rng);
    for (int i = 0; i < width; ++i) {
      map[f].push_back({B, "", id++, width == 1 ? 1 : i, {}});
    }
    if (!f) continue;
    auto& from = map[f-1];
    const auto& to = map[f];
    if (width == 1) {
      for (auto& node : from) node.next_ids.push_back(to.front().node_id);
      continue;
    }
    const int common = std::min(prev, width);
    for (int i = 0; i < common; ++i) from[i].next_ids.push_back(to[i].node_id);
    const int fork = std::uniform_int_distribution<int>(1, common - 1)(rng);
    for (int i = 1; i < common; ++i) {
      const int direction = std::uniform_int_distribution<int>(i == fork ? 1 : 0, 4)(rng);
      if (direction == 0) continue;
      if (direction <= 2) from[i-1].next_ids.push_back(to[i].node_id);
      else from[i].next_ids.insert(from[i].next_ids.begin(), to[i-1].node_id);
    }
    if (width != prev) from.back().next_ids.push_back(to.back().node_id);
  }
  return map;
}

inline void AssignRooms(TowerMap& map, std::mt19937& rng) {
  for (int f = 0; f < levels; ++f) {
    auto& row = map[f];
    std::vector<T> types(rules[f].slots, rules[f].slots + row.size());
    // 同一岔路尽量提供不同房间。先随机排列，同分时保留先抽到的方案。
    int best = 100;
    for (int trial = 0; trial < 6 && best > 0; ++trial) {
      std::shuffle(types.begin(), types.end(), rng);
      int repeats = 0;
      if (f > 0) {
        for (const auto& parent : map[f-1]) {
          unsigned seen = 0;
          for (int id : parent.next_ids) {
            // Paths 按楼层连续编号。
            const auto type = types[id - row.front().node_id];
            const unsigned bit = 1u << static_cast<unsigned>(type);
            if (seen & bit) ++repeats;
            seen |= bit;
          }
        }
      }
      if (repeats >= best) continue;
      best = repeats;
      for (size_t j = 0; j < row.size(); ++j) row[j].type = types[j];
    }
  }
  // 可选商店不能与上下层商店相连。倒数第二层优先保证每条路线可休息。
  for (int f : {3, 13}) {
    for (auto& node : map[f]) {
      if (node.type != S) continue;
      for (const auto& lower : map[f-1]) {
        const auto& ids = lower.next_ids;
        if (std::find(ids.begin(), ids.end(), node.node_id) == ids.end()) continue;
        if (lower.type == S || (f == 13 && ids.size() == 1)) node.type = f == 13 ? R : B;
      }
      if (f == 3) {
        for (const auto& upper : map[f+1]) {
          const auto& ids = node.next_ids;
          if (upper.type == S && std::find(ids.begin(), ids.end(), upper.node_id) != ids.end())
            node.type = B;
        }
      }
    }
  }
}

// ValidateTower 验证逐层入边和出口。再从塔顶往下计算每个节点能走到的商店与精英数。
inline bool Valid(const TowerMap& map) {
  if (map.size() != levels || !ValidateTower(map)) return false;
  std::set<std::vector<int>> exits;
  for (const auto& start : map.front()) {
    if (!exits.insert(start.next_ids).second) return false;
  }
  struct Reach { int least = levels; int most = -1; bool early_shop = false; };
  std::vector<Reach> next;
  for (int f = levels - 1; f >= 0; --f) {
    const auto& row = map[f];
    const int width = static_cast<int>(row.size());
    if (width < rules[f].low || width > rules[f].high) return false;
    std::vector<Reach> here(row.size());
    int previous = -1;
    bool shop = false, elite = false;
    for (int i = 0; i < static_cast<int>(row.size()); ++i) {
      const auto& node = row[i];
      const auto& allowed = rules[f].slots;
      if (std::find(allowed, allowed + 4, node.type) == allowed + 4) return false;
      shop |= node.type == S;
      elite |= node.type == X;
      auto& reach = here[i];
      reach.early_shop = node.type == S && f >= 2 && f <= 4;
      if (node.type == Z) {
        reach.least = reach.most = 0;
        continue;
      }
      bool rest = false;
      for (int j = 0; j < static_cast<int>(next.size()); ++j) {
        if (!AreMapNodesConnected(map, f, i, j)) continue;
        const auto& dest = map[f+1][j];
        const int column = dest.type == Z ? 1 : dest.column;
        if (j < previous || std::abs(column - node.column) > 1) return false;
        previous = j;
        if (node.type == dest.type && (node.type == S || node.type == R || node.type == X))
          return false;
        rest |= dest.type == R;
        reach.early_shop |= next[j].early_shop;
        reach.least = std::min(reach.least, next[j].least + (node.type == X));
        reach.most = std::max(reach.most, next[j].most + (node.type == X));
      }
      if (reach.most < 0 || (f == 12 && !rest) || (f == 0 && !reach.early_shop)) return false;
    }
    if (f == 4 && (!shop || !elite)) return false;
    next.swap(here);
  }
  return std::any_of(next.begin(), next.end(), [](const Reach& r) { return r.least == 0; }) &&
         std::any_of(next.begin(), next.end(), [](const Reach& r) { return r.most >= 2; });
}

template<class Check>
TowerMap Generate(unsigned seed, bool& fallback, Check check) {
  for (unsigned attempt = 0; attempt < 32; ++attempt) {
    std::seed_seq salt{seed, 0x4d4150u, kTowerVersion, attempt};
    std::mt19937 rng(salt);
    auto map = Paths(rng);
    AssignRooms(map, rng);
    if (check(map)) {
      fallback = false;
      return map;
    }
  }
  fallback = true;
  std::fprintf(stderr, "Tower generation fallback: seed=%u version=%u attempts=32\n",
               seed, kTowerVersion);
  return MakeFixedTower();
}
}  // namespace tower
}  // namespace core
