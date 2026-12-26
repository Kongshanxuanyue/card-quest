#include "Run.h"

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <random>
#include <set>
#include <sstream>
#include <utility>

#include "RunInternal.h"

#include "NodeProtocol.h"
#include "Shop.h"
#include "EventOffer.h"
#include "TowerGenerator.h"
#include "content/Content.h"

namespace core {
namespace {

RunPlayer MakeRunPlayer(CharacterId id) {
  const CharacterDef& character = GetCharacter(id);
  RunPlayer player;
  player.id = character.id;
  player.name = character.name;
  player.max_hp = character.max_hp;
  player.hp = player.max_hp;
  player.deck = character.deck;
  player.relics = character.relics;
  return player;
}

// [C集成-07] C（刘建韬）：房间操作默认走主机席位，非法席位回退到 0，避免越界。
int SeatIndex(const std::vector<RunPlayer>& players, int seat) {
  return seat >= 0 && seat < static_cast<int>(players.size()) ? seat : 0;
}

const MapNode* FindMapNode(const std::vector<std::vector<MapNode>>& map,
                           int floor, int index) {
  if (floor < 0 || index < 0) {
    return nullptr;
  }

  const auto floor_index = static_cast<std::size_t>(floor);
  const auto node_index = static_cast<std::size_t>(index);
  if (floor_index >= map.size() || node_index >= map[floor_index].size()) {
    return nullptr;
  }

  return &map[floor_index][node_index];
}

bool Reachable(const TowerMap& map, int floor, int arrived, int index) {
  if (floor == 0) return FindMapNode(map, 0, index) != nullptr;
  return floor > 0 && AreMapNodesConnected(map, floor - 1, arrived, index);
}

// 保留末尾空字段，避免把缺少玩家信息等截断消息当成有效快照。
std::vector<std::string> SplitFields(const std::string& text, char delimiter) {
  std::vector<std::string> fields;
  std::size_t start = 0;
  while (true) {
    const auto end = text.find(delimiter, start);
    fields.push_back(text.substr(start, end - start));
    if (end == std::string::npos) {
      return fields;
    }
    start = end + 1;
  }
}

template <typename T>
bool ParseNumber(const std::string& text, T& value) {
  if (text.empty() || text.find_first_not_of("0123456789") != std::string::npos) {
    return false;
  }
  std::istringstream input(text);
  return static_cast<bool>(input >> value) && input.eof();
}

bool ParseNodeIndex(const std::string& text, int& index) {
  if (text == "-1") {
    index = -1;
    return true;
  }
  return ParseNumber(text, index);
}

bool IsCombatNode(NodeType type) {
  return type == NodeType::kBattle || type == room::kElite || type == NodeType::kBoss;
}

// MAP 用“类型:敌人ID”编码节点；非战斗节点后半段为空。
const char* NodeTypeTag(NodeType type) {
  switch (type) {
    case NodeType::kBoss: return "boss";
    case room::kElite: return "elite";
    case room::kShop: return "shop";
    case room::kEvent: return "event";
    case room::kRest: return "rest";
    default: return "battle";
  }
}

bool ParseFloor(const std::string& text, std::vector<MapNode>& nodes) {
  const auto entries = SplitFields(text, ',');
  if (entries.size() != nodes.size()) {
    return false;
  }
  std::size_t index = 0;
  for (const auto& entry : entries) {
    const auto colon = entry.find(':');
    if (colon == std::string::npos) {
      return false;
    }
    const auto tag = entry.substr(0, colon);
    const auto payload = entry.substr(colon + 1);
    NodeType type = NodeType::kBattle;
    if (tag == "battle") type = NodeType::kBattle;
    else if (tag == "boss") type = NodeType::kBoss;
    else if (tag == "elite") type = room::kElite;
    else if (tag == "shop") type = room::kShop;
    else if (tag == "event") type = room::kEvent;
    else if (tag == "rest") type = room::kRest;
    else return false;
    if (!IsCombatNode(type) && !payload.empty()) {
      return false;
    }
    auto& node = nodes[index++];
    node.type = type;
    node.enemy_id = payload;
  }
  return true;
}

std::vector<int> RewardPool(CharacterId id) {
  auto cards = RewardCardIds(id);
  std::sort(cards.begin(), cards.end());
  cards.erase(std::unique(cards.begin(), cards.end()), cards.end());
  return cards;
}

bool ParseCardIds(const std::string& text, std::vector<int>& cards) {
  cards.clear();
  if (text.empty()) {
    return true;
  }
  for (const auto& field : SplitFields(text, ',')) {
    int id = 0;
    if (!ParseNumber(field, id) || GetCard(id).id != id) {
      return false;
    }
    cards.push_back(id);
  }
  return true;
}

void AppendCardIds(std::string& snapshot, const std::vector<int>& cards) {
  for (std::size_t i = 0; i < cards.size(); ++i) {
    if (i != 0) {
      snapshot += ',';
    }
    snapshot += std::to_string(cards[i]);
  }
}

}  // namespace

// 固定预览图。各行依次为类型、待揭晓的敌人、局内 ID、列号和下一层 ID。
TowerMap MakeFixedTower() {
  using T = NodeType;
  return {
    // 第 1 层
    {{T::kBattle, "", 0, 0, {3, 4}},
     {T::kBattle, "", 1, 1, {4, 5}},
     {T::kBattle, "", 2, 2, {5}}},
    // 第 2 层
    {{T::kBattle, "", 3, 0, {6, 7}},
     {room::kEvent, "", 4, 1, {7}},
     {T::kBattle, "", 5, 2, {7, 8}}},
    // 第 3 层
    {{room::kShop, "", 6, 0, {9}},
     {T::kBattle, "", 7, 1, {9, 10, 11}},
     {room::kEvent, "", 8, 2, {11}}},
    // 第 4 层
    {{T::kBattle, "", 9, 0, {12}},
     {room::kRest, "", 10, 1, {12, 13, 14}},
     {T::kBattle, "", 11, 2, {14}}},
    // 第 5 层
    {{room::kShop, "", 12, 0, {15, 16}},
     {T::kBattle, "", 13, 1, {16}},
     {room::kElite, "", 14, 2, {16, 17}}},
    // 第 6 层
    {{room::kRest, "", 15, 0, {18, 19}},
     {room::kEvent, "", 16, 1, {19}},
     {T::kBattle, "", 17, 2, {19, 20}}},
    // 第 7 层
    {{room::kElite, "", 18, 0, {21, 22}},
     {T::kBattle, "", 19, 1, {22}},
     {room::kEvent, "", 20, 2, {22, 23}}},
    // 第 8 层
    {{room::kEvent, "", 21, 0, {24}},
     {T::kBattle, "", 22, 1, {24, 25, 26}},
     {room::kRest, "", 23, 2, {26}}},
    // 第 9 层
    {{T::kBattle, "", 24, 0, {27, 28}},
     {room::kShop, "", 25, 1, {28}},
     {room::kEvent, "", 26, 2, {28, 29}}},
    // 第 10 层
    {{room::kRest, "", 27, 0, {30}},
     {T::kBattle, "", 28, 1, {30, 31, 32}},
     {room::kElite, "", 29, 2, {32}}},
    // 第 11 层
    {{room::kEvent, "", 30, 0, {33, 34}},
     {room::kShop, "", 31, 1, {34}},
     {T::kBattle, "", 32, 2, {34, 35}}},
    // 第 12 层
    {{T::kBattle, "", 33, 0, {36}},
     {room::kElite, "", 34, 1, {36, 37, 38}},
     {room::kEvent, "", 35, 2, {38}}},
    // 第 13 层
    {{T::kBattle, "", 36, 0, {39}},
     {T::kBattle, "", 37, 1, {39, 40, 41}},
     {room::kShop, "", 38, 2, {41}}},
    // 第 14 层
    {{room::kRest, "", 39, 0, {42}},
     {room::kShop, "", 40, 1, {42}},
     {room::kRest, "", 41, 2, {42}}},
    // 第 15 层
    {{T::kBoss, "", 42, 1, {}}},
  };
}

bool ValidateTower(const TowerMap& map) {
  if (map.size() < 2) return false;
  std::set<int> ids;
  std::set<int> incoming;
  for (std::size_t f = 0; f < map.size(); ++f) {
    const bool top = f + 1 == map.size();
    const auto& row = map[f];
    if (top ? row.size() != 1 : (row.size() < 2 || row.size() > 4)) return false;
    std::set<int> columns;
    std::set<int> destinations;
    for (const auto& node : row) {
      const auto* route = node_protocol::FindRoute(node.type);
      if (!route || (node.type == NodeType::kBoss) != top ||
          (route->scene != node_protocol::Scene::kBattle && !node.enemy_id.empty()) ||
          node.node_id < 0 || !ids.insert(node.node_id).second ||
          node.column < 0 || node.column >= 4 || !columns.insert(node.column).second ||
          (f > 0 && !incoming.count(node.node_id)) || node.next_ids.empty() != top) {
        return false;
      }
      std::set<int> edges;
      for (int id : node.next_ids) {
        if (!edges.insert(id).second) return false;
        destinations.insert(id);
      }
    }
    // 下一层每个节点都要有入边，且不能有多余的目标 ID。
    if (f > 0 && incoming.size() != row.size()) return false;
    incoming.swap(destinations);
  }
  return true;
}

bool AreMapNodesConnected(const std::vector<std::vector<MapNode>>& map,
                          int from_floor, int from_index, int to_index) {
  const auto* source = FindMapNode(map, from_floor, from_index);
  if (!source || source->node_id < 0) return false;
  const MapNode* target = FindMapNode(map, from_floor + 1, to_index);
  if (!target || target->node_id < 0) return false;
  const auto& edges = source->next_ids;
  return std::find(edges.begin(), edges.end(), target->node_id) != edges.end();
}

BattlePayout PreviewPayout(const RunPlayer& player, NodeType type) {
  BattlePayout payout;
  if (type == NodeType::kBattle) payout.coins = kBattleCoins;
  if (type != room::kElite) return payout;

  payout.coins = kEliteCoins;
  // Relics() 只返回已接入战斗的遗物，排除其他职业和本人已持有的物品。
  for (const auto& relic : Relics()) {
    if (relic.id.empty() || (relic.owner != kRelicUniversal &&
        relic.owner != static_cast<int>(player.id))) continue;
    if (std::find(player.relics.begin(), player.relics.end(), relic.id) ==
        player.relics.end()) {
      payout.relic_ids.push_back(relic.id);
    }
  }
  if (payout.relic_ids.empty()) payout.coins += kRelicReplacementCoins;
  return payout;
}

struct Run::Impl {
  unsigned seed = 0;
  unsigned last_seed = 0;
  unsigned tower_version = 0;
  bool tower_fallback = false;
  int floor = 0;
  int chosen_node = -1;
  std::vector<int> visited;
  int vote_node = -1;
  bool cooperative = false;
  bool chapter_finished = false;
  unsigned boss_hp_seats = 0;
  bool received_reward = false;
  bool preview = false;
  bool tower = false;
  Layout layout = Layout::kSeeded;
  ShopStock shop;
  EventOffer event;
  unsigned events_seen = 0;
  std::vector<RunPlayer> players;
  std::vector<std::vector<MapNode>> map;
  std::vector<std::vector<int>> reward_cards;
  std::vector<LootDrop> loot;

  bool CanRollRewards() const {
    if (preview || chapter_finished || chosen_node < 0 ||
        players.size() != (cooperative ? 2u : 1u)) return false;
    const auto type = map[floor][chosen_node].type;
    return type == NodeType::kBattle || type == room::kElite;
  }

  // 调用前已验证选中节点和结算条件。战败不计入走过的路线。
  void ResolveNode(bool cleared) {
    if (cleared) visited.push_back(chosen_node);
    shop = {};
    event = {};
    chosen_node = vote_node = -1;
    reward_cards.clear();
    loot.clear();
    if (!cleared || floor + 1 == static_cast<int>(map.size())) {
      chapter_finished = true;
    } else {
      ++floor;
    }
  }

  bool RewardsPending() const {
    return !reward_cards.empty() || !loot.empty();
  }

  bool CanSelect() const {
    return !chapter_finished && chosen_node < 0 && !RewardsPending();
  }

};

Run& Run::Get() {
  static Run run;
  return run;
}

Run::Run() : impl_(std::make_unique<Impl>()) {}

Run::~Run() = default;

void Run::NewGame(CharacterId id, unsigned seed) {
  StartTowerRun(id, seed);
}

bool Run::quick_mode() const { return impl_->layout == Layout::kQuick; }
bool Run::cooperative() const { return impl_->cooperative; }

int Run::source_level() const {
  if (floor() < 0 || floor() >= floor_count()) return 0;
  return quick_mode() ? tower::quick_sources[floor()] : floor() + 1;
}

unsigned Run::tower_version() const { return impl_->tower_version; }
bool Run::tower_fallback() const { return impl_->tower_fallback; }

void Run::StartTowerRun(CharacterId id, unsigned seed, Layout layout) {
  Impl next;
  next.tower = true;
  next.seed = next.last_seed = seed ? seed : std::max(1u, std::random_device{}());
  next.tower_version = kTowerVersion;
  next.layout = layout;
  switch (layout) {
    case Layout::kSeeded:
      next.map = tower::Generate(next.seed, next.tower_fallback, tower::Valid);
      break;
    case Layout::kFixed: next.map = MakeFixedTower(); break;
    case Layout::kQuick: next.map = tower::QuickMap(); break;
  }
  next.players.push_back(MakeRunPlayer(id));
  *impl_ = std::move(next);
}

bool Run::StartMapPreview(CharacterId id, const TowerMap& layout,
                          const std::vector<int>& visited_ids) {
  if (visited_ids.size() >= layout.size() || !ValidateTower(layout)) return false;
  Impl next;
  next.preview = true;
  for (int node_id : visited_ids) {
    const auto& row = layout[next.floor];
    const auto it = std::find_if(row.begin(), row.end(), [node_id](const MapNode& n) {
      return n.node_id == node_id;
    });
    if (it == row.end()) return false;
    const int index = static_cast<int>(it - row.begin());
    if (next.floor > 0 &&
        !AreMapNodesConnected(layout, next.floor - 1, next.visited.back(), index)) {
      return false;
    }
    next.visited.push_back(index);
    ++next.floor;
  }
  next.map = layout;
  next.players.push_back(MakeRunPlayer(id));
  *impl_ = std::move(next);
  return true;
}

std::unique_ptr<Run> Run::CreateTowerPreview(Layout layout) const {
  if (impl_->players.size() != 1 || impl_->cooperative) return nullptr;
  std::unique_ptr<Run> preview(new Run());
  preview->StartTowerRun(impl_->players.front().id, seed(), layout);
  preview->impl_->tower = false;
  preview->impl_->preview = true;
  preview->impl_->players = impl_->players;
  // 试用钱包只存在于预览副本，足够体验一次买牌、遗物和删牌。
  preview->impl_->players.front().coins = 180;
  preview->impl_->players.front().shop_removals = 0;
  return preview;
}

bool Run::AdvancePreview(int index) {
  if (!impl_->preview || boss_floor() || !CanEnterNode(index)) return false;
  impl_->visited.push_back(index);
  impl_->vote_node = -1;
  ++impl_->floor;
  return true;
}

void Run::NewCoopGame(CharacterId host, unsigned seed) {
  Impl next;
  next.cooperative = true;
  next.tower = true;  // 联机也使用十五层塔，房间票据和房间节点都按塔规则处理
  next.seed = next.last_seed = seed ? seed : std::max(1u, std::random_device{}());
  next.layout = Layout::kSeeded;
  next.tower_version = kTowerVersion;
  next.map = tower::Generate(next.seed, next.tower_fallback, tower::Valid);
  // 战斗节点的敌人由 ChooseNode 按层生成，MAP 只同步结构，避免提前固定敌人。
  next.players.push_back(MakeRunPlayer(host));
  *impl_ = std::move(next);
}

void Run::SetCharacter(int player_index, CharacterId id) {
  auto& players = impl_->players;
  const int seat_count = impl_->cooperative ? 2 : 1;
  if (players.empty() || player_index < 0 || player_index >= seat_count ||
      impl_->RewardsPending() || impl_->chapter_finished) {
    return;
  }

  const auto index = static_cast<std::size_t>(player_index);
  // 联机开局只创建主机，客户端选定角色后再加入席位 1。
  if (index == players.size()) {
    players.push_back(MakeRunPlayer(id));
    return;
  }

  players[index] = MakeRunPlayer(id);
}

void Run::Reset() {
  Impl next;
  // 结算界面在清空本局之后仍可读取这局的种子。
  next.last_seed = impl_->last_seed;
  *impl_ = std::move(next);
}

unsigned Run::seed() const { return impl_->seed; }

unsigned Run::last_seed() const { return impl_->last_seed; }

int Run::floor() const { return impl_->floor; }

bool Run::boss_floor() const { return floor() == floor_count() - 1; }

int Run::floor_count() const { return static_cast<int>(impl_->map.size()); }

const std::vector<std::vector<MapNode>>& Run::map() const {
  return impl_->map;
}

const std::vector<RunPlayer>& Run::players() const { return impl_->players; }

void Run::SetHp(int player_index, int hp) {
  if (player_index < 0 ||
      static_cast<std::size_t>(player_index) >= impl_->players.size()) {
    return;
  }

  auto& player = impl_->players[static_cast<std::size_t>(player_index)];
  player.hp = std::max(0, std::min(hp, player.max_hp));
  // 战斗场景在结束时回写生命。非战斗房间的扣血、治疗不触发战斗结算。
  if (impl_->preview || chosen_node() < 0 || CurrentEnemy().enemy_id.empty()) return;
  const bool defeated = std::none_of(impl_->players.begin(), impl_->players.end(),
                                     [](const RunPlayer& p) { return p.hp > 0; });
  if (defeated) {
    impl_->ResolveNode(false);
  } else if (boss_floor()) {
    // 双人按席位回写，等两份结果齐全后再判胜，重复写同一席位不计数。
    impl_->boss_hp_seats |= 1u << player_index;
    if (impl_->boss_hp_seats == (impl_->cooperative ? 3u : 1u)) {
      impl_->ResolveNode(true);
    }
  }
}

std::vector<PlayerSetup> Run::MakeSetups() const {
  std::vector<PlayerSetup> setups;
  setups.reserve(impl_->players.size());
  for (const auto& player : impl_->players) {
    setups.push_back({player.id, player.name, player.hp, player.max_hp,
                      player.deck, player.relics});
  }
  return setups;
}

std::vector<std::vector<int>> Run::RollReward() {
  if (!impl_->CanRollRewards() || !impl_->reward_cards.empty()) {
    return impl_->reward_cards;
  }

  std::seed_seq seeds{impl_->seed, static_cast<unsigned>(impl_->floor), 0u};
  std::mt19937 random(seeds);
  std::vector<std::vector<int>> rewards;
  rewards.reserve(impl_->players.size());
  for (const auto& player : impl_->players) {
    auto cards = RewardPool(player.id);
    std::shuffle(cards.begin(), cards.end(), random);
    if (cards.size() > 3) {
      cards.resize(3);
    }
    rewards.push_back(std::move(cards));
  }
  // 选牌页与战斗场景可能按不同顺序请求奖励，统一由 RollLoot 的缓存防重。
  RollLoot();
  impl_->reward_cards = std::move(rewards);
  return impl_->reward_cards;
}

std::vector<std::vector<int>> Run::EnsureReward() { return RollReward(); }

std::vector<LootDrop> Run::RollLoot() {
  if (!impl_->CanRollRewards() || !impl_->loot.empty()) {
    return impl_->loot;
  }

  std::seed_seq seeds{impl_->seed, static_cast<unsigned>(impl_->floor), 1u};
  std::mt19937 random(seeds);
  std::vector<LootDrop> drops;
  drops.reserve(impl_->players.size());
  std::vector<int> coins;
  coins.reserve(impl_->players.size());
  for (auto& player : impl_->players) {
    const auto payout = PreviewPayout(player, current_node_type());
    coins.push_back(payout.coins);
    std::string id;
    if (!payout.relic_ids.empty()) {
      std::uniform_int_distribution<std::size_t> pick(0, payout.relic_ids.size() - 1);
      id = payout.relic_ids[pick(random)];
      player.relics.reserve(player.relics.size() + 1);
    }
    drops.push_back({std::move(id)});
  }
  // 先准备界面用的副本，确保所有遗物就绪后再发给玩家。
  auto loot = drops;
  for (std::size_t i = 0; i < drops.size(); ++i) {
    impl_->players[i].coins += coins[i];
    if (!drops[i].relic.empty()) {
      impl_->players[i].relics.push_back(std::move(drops[i].relic));
    }
  }
  impl_->loot = std::move(loot);
  return impl_->loot;
}

const std::vector<LootDrop>& Run::last_loot() const { return impl_->loot; }

std::string Run::SerializeReward() const {
  // 主客席位各占一列，缺席或尚未生成的值保留为空字段。
  constexpr std::size_t kSeatCount = 2;
  std::string snapshot = "REWARD";
  for (std::size_t seat = 0; seat < kSeatCount; ++seat) {
    snapshot += '|';
    if (seat < impl_->reward_cards.size()) {
      AppendCardIds(snapshot, impl_->reward_cards[seat]);
    }
  }
  for (std::size_t seat = 0; seat < kSeatCount; ++seat) {
    snapshot += '|';
    if (seat < impl_->loot.size()) {
      snapshot += impl_->loot[seat].relic;
    }
  }
  for (std::size_t seat = 0; seat < kSeatCount; ++seat) {
    snapshot += '|';
    if (seat < impl_->players.size()) {
      AppendCardIds(snapshot, impl_->players[seat].deck);
    }
  }
  for (std::size_t seat = 0; seat < kSeatCount; ++seat) {
    snapshot += '|';
    if (seat < impl_->players.size()) {
      snapshot += std::to_string(impl_->players[seat].hp);
    }
  }
  // [C集成-11] C（刘建韬）：把主机 RollLoot 后的铜钱随奖励一起下发，
  // 客户端不再按层数公式猜余额，避免覆盖商店、事件和精英奖励的收支。
  for (std::size_t seat = 0; seat < kSeatCount; ++seat) {
    snapshot += '|';
    if (seat < impl_->players.size()) {
      snapshot += std::to_string(impl_->players[seat].coins);
    }
  }
  return snapshot;
}

bool Run::ApplyReward(const std::string& line) {
  // 联机也用 tower 标记来支持房间票据，不能把联机局当成单人塔拒掉。
  // [C集成-07] C（刘建韬）：联机塔允许奖励结算，只有单人塔继续拒绝。
  if (impl_->preview || (impl_->tower && !impl_->cooperative) || boss_floor()) return false;
  const auto fields = SplitFields(line, '|');
  const std::size_t seats = impl_->cooperative ? 2u : 1u;
  // [C集成-11] C（刘建韬）：新格式在末尾追加主/客铜钱两个字段；仍兼容旧 9 段奖励行。
  const bool with_coins = fields.size() == 11;
  if ((fields.size() != 9 && !with_coins) || fields[0] != "REWARD" ||
      impl_->chapter_finished || impl_->players.size() != seats) {
    return false;
  }
  // 单机也保留四个空客席字段，避免把错位或截断的双人消息当作单人奖励。
  if (seats == 1 && (!fields[2].empty() || !fields[4].empty() ||
                     !fields[6].empty() || !fields[8].empty() ||
                     (with_coins && !fields[10].empty()))) {
    return false;
  }

  auto players = impl_->players;
  std::vector<std::vector<int>> offers(seats);
  std::vector<LootDrop> loot(seats);
  for (std::size_t i = 0; i < seats; ++i) {
    auto& player = players[i];
    if (!ParseCardIds(fields[1 + i], offers[i]) ||
        !ParseCardIds(fields[5 + i], player.deck) ||
        !ParseNumber(fields[7 + i], player.hp) || player.hp > player.max_hp) {
      return false;
    }

    // 候选牌遵循主机的角色池和去重规则，牌组则允许同一张牌出现多次。
    auto pool = RewardPool(player.id);
    if (offers[i].size() != std::min<std::size_t>(3, pool.size())) {
      return false;
    }
    for (int id : offers[i]) {
      const auto it = std::find(pool.begin(), pool.end(), id);
      if (it == pool.end()) {
        return false;
      }
      pool.erase(it);
    }

    // [C集成-11] C（刘建韬）：奖励行携带主机结算后的铜钱时直接采用；
    // 旧 9 段格式没有铜钱字段，保留本地余额，不再按层数重算覆盖商店和事件收支。
    if (with_coins) {
      int coins = 0;
      if (!ParseNumber(fields[9 + i], coins) || coins < 0) {
        return false;
      }
      player.coins = coins;
    }
    // 仅替换本轮追加的遗物，保留之前楼层获得的同名遗物。
    if (i < impl_->loot.size() && !impl_->loot[i].relic.empty()) {
      player.relics.pop_back();
    }
    const auto& id = fields[3 + i];
    if (!id.empty()) {
      const auto& relic = GetRelic(id);
      if (relic.id != id || (relic.owner != kRelicUniversal &&
                             relic.owner != static_cast<int>(player.id))) {
        return false;
      }
      player.relics.push_back(id);
      loot[i].relic = id;
    }
  }

  impl_->players = std::move(players);
  impl_->reward_cards = std::move(offers);
  impl_->loot = std::move(loot);
  impl_->received_reward = true;
  return true;
}

void Run::TakeReward(int host_index, int client_index) {
  if (impl_->received_reward || impl_->reward_cards.empty() || !impl_->CanRollRewards()) {
    return;
  }

  const int choices[] = {host_index, client_index};
  for (std::size_t i = 0; i < impl_->reward_cards.size(); ++i) {
    if (choices[i] < -1 ||
        (choices[i] >= 0 &&
         static_cast<std::size_t>(choices[i]) >= impl_->reward_cards[i].size())) {
      return;
    }
  }

  // 先为双方选中的牌预留空间，再统一写入奖励并推进。
  // [C集成-08] C（刘建韬）：铜钱已由 RollLoot 按节点实际奖励累加，
  // 这里不能再按层数重算覆盖，否则会冲掉商店消费、事件收支和精英奖励。
  for (std::size_t i = 0; i < impl_->reward_cards.size(); ++i) {
    if (choices[i] >= 0) {
      auto& deck = impl_->players[i].deck;
      deck.reserve(deck.size() + 1);
    }
  }
  RollLoot();
  for (std::size_t i = 0; i < impl_->reward_cards.size(); ++i) {
    if (choices[i] >= 0) {
      const auto index = static_cast<std::size_t>(choices[i]);
      impl_->players[i].deck.push_back(impl_->reward_cards[i][index]);
    }
  }

  impl_->ResolveNode(true);
}

bool Run::chapter_finished() const { return impl_->chapter_finished; }

Run::RoomTicket Run::room_ticket() const {
  return (impl_->tower || impl_->preview) && chosen_node() >= 0 ? sequence_ : 0;
}

bool Run::CompleteRoom(NodeType expected, RoomTicket ticket) {
  if (!ticket || ticket != room_ticket() || current_node_type() != expected ||
      impl_->chapter_finished || impl_->RewardsPending()) return false;
  impl_->ResolveNode(true);
  return true;
}

const ShopStock* Run::shop(RoomTicket ticket, int) const {
  return ticket && ticket == room_ticket() && current_node_type() == room::kShop
      ? &impl_->shop : nullptr;
}

// [C集成-07] C（刘建韬）：按席位购买，主机/客户端各自结算。
bool Run::BuyShopItem(RoomTicket ticket, int index, int seat) {
  const int actual = SeatIndex(impl_->players, seat);
  return shop(ticket) && impl_->shop.Buy(impl_->players[actual], index);
}

// [C集成-07] C（刘建韬）：按席位移除卡牌。
bool Run::RemoveShopCard(RoomTicket ticket, int index, int seat) {
  const int actual = SeatIndex(impl_->players, seat);
  return shop(ticket) && impl_->shop.Remove(impl_->players[actual], index);
}

bool Run::LeaveShop(RoomTicket ticket) { return CompleteRoom(room::kShop, ticket); }
const EventOffer* Run::event_offer(RoomTicket ticket, int) const {
  return ticket && ticket == room_ticket() && current_node_type() == room::kEvent
      ? &impl_->event : nullptr;
}

// [C集成-07] C（刘建韬）：事件按席位结算并记录诊断日志。
bool Run::ResolveEvent(RoomTicket ticket, EventAction action, int target, int seat) {
  const auto* offer = event_offer(ticket);
  if (!offer) return false;
  const int actual = SeatIndex(impl_->players, seat);
  auto next = impl_->players[actual];
  const bool applied = offer->Apply(next, action, target);
  const bool completed = applied && CompleteRoom(room::kEvent, ticket);
  if (!completed) return false;
  impl_->players[actual] = std::move(next);
  ++impl_->events_seen;
  return true;
}

bool Run::CompleteEvent(RoomTicket ticket, int seat) {
  return ResolveEvent(ticket, EventAction::kLeave, -1, seat);
}

// [C集成-07] C（刘建韬）：休息只恢复当前席位角色。
bool Run::ConfirmRest(RoomTicket ticket, int seat) {
  if (!CompleteRoom(room::kRest, ticket)) return false;
  // 每个席位只恢复自己的角色，联机时由客户端同步自己的状态。
  const int actual = SeatIndex(impl_->players, seat);
  auto& player = impl_->players[actual];
  player.hp += RestAmount(player);
  return true;
}

int Run::chosen_node() const { return impl_->chosen_node; }

int Run::arrived_node() const {
  return impl_->visited.empty() ? -1 : impl_->visited.back();
}

int Run::visited_node(int floor_index) const {
  if (floor_index < 0 || static_cast<std::size_t>(floor_index) >= impl_->visited.size()) {
    return -1;
  }
  return impl_->visited[static_cast<std::size_t>(floor_index)];
}

bool Run::CanEnterNode(int index) const {
  return impl_->CanSelect() && Reachable(impl_->map, floor(), arrived_node(), index);
}

// [C集成-07] C（刘建韬）：按席位打开房间，联机双方各自初始化自己的商店/事件。
void Run::ChooseNode(int index, int seat) {
  if (!CanEnterNode(index)) return;
  const int actual = SeatIndex(impl_->players, seat);
  auto& node = impl_->map[floor()][index];
  const auto* route = node_protocol::FindRoute(node.type);
  if (!route) return;
  if (!impl_->preview && route->scene == node_protocol::Scene::kBattle) {
    if (impl_->tower && node.enemy_id.empty()) {
      // 只回看已结算的同类房间。预览、失败重试及其他房间不占用历史。
      std::vector<std::string> recent;
      for (int f = floor() - 1; f >= 0 && recent.size() < 2; --f) {
        const auto& past = impl_->map[f][impl_->visited[f]];
        if (past.type == node.type) recent.insert(recent.begin(), past.enemy_id);
      }
      auto pool = TowerEnemyPool(source_level(), node.type, recent);
      if (pool.empty() && node.type != NodeType::kBattle) {
        // [C集成-07] C（刘建韬）：精英/首领在部分楼层没有专属配置，
        // 退回普通战敌人，避免联机等不到 BATTLE。
        pool = TowerEnemyPool(source_level(), NodeType::kBattle, recent);
      }
      if (pool.empty()) return;
      std::seed_seq salt{seed(), 0x454e4du, static_cast<unsigned>(node.node_id)};
      std::mt19937 random(salt);
      node.enemy_id = pool[std::uniform_int_distribution<size_t>(0, pool.size() - 1)(random)];
      if (quick_mode() && node.type == NodeType::kBoss) node.enemy_id = "quick_" + node.enemy_id;
    }
    const auto& enemy = GetEnemy(node.enemy_id);
    if (enemy.hp <= 0 || enemy.pattern.empty()) return;
  }
  if (node.type == room::kShop) {
    impl_->shop = ShopStock::Open(impl_->players[actual], seed(), node.node_id);
  } else if (node.type == room::kEvent) {
    impl_->event =
        EventOffer::Open(impl_->players[actual].id, seed(), impl_->events_seen, node.node_id);
  }
  impl_->chosen_node = index;
  impl_->boss_hp_seats = 0;
  if (impl_->tower || impl_->preview) ++sequence_;
}

void Run::CancelFailedBattleStart() {
  if (!impl_->chapter_finished && !impl_->RewardsPending() &&
      !CurrentEnemy().enemy_id.empty()) {
    impl_->chosen_node = -1;
  }
}

const MapNode& Run::CurrentEnemy() const {
  static const MapNode no_enemy{};
  const MapNode* enemy = FindMapNode(impl_->map, impl_->floor, impl_->chosen_node);
  return enemy == nullptr ? no_enemy : *enemy;
}

NodeType Run::current_node_type() const { return CurrentEnemy().type; }

void Run::SetVote(int index) {
  if (index == -1 ? impl_->CanSelect() : CanEnterNode(index)) {
    impl_->vote_node = index;
  }
}

int Run::vote_node() const { return impl_->vote_node; }

std::string Run::SerializeMap() const {
  if (impl_->preview || (impl_->tower && !impl_->cooperative)) return {};
  std::string snapshot = "MAP|" + std::to_string(floor()) + '|' +
                         std::to_string(seed()) + '|' +
                         std::to_string(vote_node()) + '|' +
                         std::to_string(arrived_node());
  for (const auto& nodes : impl_->map) {
    snapshot += '|';
    for (std::size_t i = 0; i < nodes.size(); ++i) {
      if (i != 0) {
        snapshot += ',';
      }
      const auto& node = nodes[i];
      // 联机十五层包含战斗、精英、首领、商店、事件和休息，全部按类型编码。
      snapshot += NodeTypeTag(node.type);
      snapshot += ':';
      snapshot += node.enemy_id;
    }
  }
  // [C集成-07] C（刘建韬）：玩家段增加铜钱，客户端据此显示同层收益。
  for (const auto& player : impl_->players) {
    snapshot += '|' + player.name + ';' + std::to_string(player.hp) + ';' +
                std::to_string(player.max_hp) + ';' + std::to_string(player.coins);
  }
  return snapshot;
}

bool Run::ApplyMap(const std::string& line) {
  constexpr std::size_t kFirstPlayer = 5 + tower::levels;
  const auto fields = SplitFields(line, '|');
  if ((fields.size() != kFirstPlayer + 1 && fields.size() != kFirstPlayer + 2) ||
      fields[0] != "MAP" || line.find_first_of("\r\n\0", 0, 3) != std::string::npos) {
    return false;
  }

  Impl next;
  int arrived = -1;
  if (!ParseNumber(fields[1], next.floor) || next.floor >= tower::levels ||
      !ParseNumber(fields[2], next.seed) || next.seed == 0 ||
      !ParseNodeIndex(fields[3], next.vote_node) || !ParseNodeIndex(fields[4], arrived)) {
    return false;
  }
  next.last_seed = next.seed;
  next.layout = Layout::kSeeded;
  next.tower = true;
  next.cooperative = fields.size() == kFirstPlayer + 2;
  next.tower_version = kTowerVersion;
  next.map = tower::Generate(next.seed, next.tower_fallback, tower::Valid);
  for (int f = 0; f < tower::levels; ++f) {
    if (!ParseFloor(fields[5 + f], next.map[f])) {
      return false;
    }
  }

  if (next.floor == 0 ? arrived != -1 : !FindMapNode(next.map, next.floor - 1, arrived)) {
    return false;
  }
  if (next.vote_node != -1 && !Reachable(next.map, next.floor, arrived, next.vote_node)) {
    return false;
  }

  // MAP 只带上一层落点。重连时没有收到的历史节点用 -1 表示。
  next.cooperative = fields.size() == kFirstPlayer + 2;
  const bool same_run = next.seed == impl_->seed && next.floor >= impl_->floor &&
                        next.cooperative == impl_->cooperative && !impl_->chapter_finished;
  if (same_run) {
    next.visited = impl_->visited;
  }
  next.visited.resize(next.floor, -1);
  if (next.floor > 0) {
    next.visited.back() = arrived;
  }

  for (std::size_t i = kFirstPlayer; i < fields.size(); ++i) {
    const auto parts = SplitFields(fields[i], ';');
    if ((parts.size() != 3 && parts.size() != 4) || parts[0].empty()) {
      return false;
    }
    // MAP 没有牌组和遗物。同局保留已同步的数据，首次按角色名匹配初始配置。
    RunPlayer player;
    const auto seat = i - kFirstPlayer;
    if (same_run && seat < impl_->players.size() && impl_->players[seat].name == parts[0]) {
      player = impl_->players[seat];
    } else {
      for (const auto& character : Characters()) {
        if (character.name == parts[0]) {
          player = MakeRunPlayer(character.id);
          break;
        }
      }
    }
    // 联机地图没有消费节点，旧格式按已完成层数恢复；新格式直接带铜钱。
    player.name = parts[0];
    if (!ParseNumber(parts[1], player.hp) || !ParseNumber(parts[2], player.max_hp) ||
        player.max_hp == 0 || player.hp > player.max_hp) {
      return false;
    }
    // [C集成-07] C（刘建韬）：MAP 带铜钱，跨层后双方铜钱保持一致。
    if (parts.size() == 4) {
      if (!ParseNumber(parts[3], player.coins) || player.coins < 0) return false;
    } else {
      player.coins = kStartingCoins + next.floor * kBattleCoins;
    }
    next.players.push_back(std::move(player));
  }

  // 整条消息通过校验后再替换，同时清掉上一战的选择和待领奖状态。
  *impl_ = std::move(next);
  return true;
}

// [C集成-07] C（刘建韬）：客户端房间结束后同步自己的席位状态。
std::string Run::SerializePlayerState(int seat) const {
  const int actual = SeatIndex(impl_->players, seat);
  const auto& player = impl_->players[actual];
  std::string snapshot = "ROOM_STATE|" + std::to_string(actual) + '|' +
                         std::to_string(player.coins) + '|' + std::to_string(player.hp) + '|' +
                         std::to_string(player.max_hp) + '|';
  for (std::size_t i = 0; i < player.relics.size(); ++i) {
    if (i != 0) snapshot += ',';
    snapshot += player.relics[i];
  }
  snapshot += '|';
  for (std::size_t i = 0; i < player.deck.size(); ++i) {
    if (i != 0) snapshot += ',';
    snapshot += std::to_string(player.deck[i]);
  }
  return snapshot;
}

// [C集成-07] C（刘建韬）：主机合并客户端房间结算结果。
bool Run::ApplyPlayerState(const std::string& line) {
  const auto fields = SplitFields(line, '|');
  if (fields.size() != 7 || fields[0] != "ROOM_STATE") return false;
  int seat = 0;
  int coins = 0;
  int hp = 0;
  int max_hp = 0;
  if (!ParseNumber(fields[1], seat) || seat < 0 ||
      seat >= static_cast<int>(impl_->players.size()) || !ParseNumber(fields[2], coins) ||
      coins < 0 || !ParseNumber(fields[3], hp) || !ParseNumber(fields[4], max_hp) ||
      max_hp <= 0 || hp < 0 || hp > max_hp) {
    return false;
  }
  std::vector<std::string> relics;
  if (!fields[5].empty()) {
    for (const auto& id : SplitFields(fields[5], ',')) {
      if (id.empty() || GetRelic(id).id != id) return false;
      relics.push_back(id);
    }
  }
  std::vector<int> deck;
  if (!ParseCardIds(fields[6], deck)) return false;

  auto& player = impl_->players[static_cast<std::size_t>(seat)];
  player.coins = coins;
  player.hp = hp;
  player.max_hp = max_hp;
  player.relics = std::move(relics);
  player.deck = std::move(deck);
  return true;
}

}  // namespace core
