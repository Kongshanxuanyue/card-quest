#include "Run.h"

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <random>
#include <sstream>
#include <utility>

#include "RunInternal.h"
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

bool ParseFloor(const std::string& text, int floor, std::vector<MapNode>& nodes) {
  const bool boss = floor == kFloorCount - 1;
  const auto entries = SplitFields(text, ',');
  if (entries.size() != (boss ? 1u : 3u)) {
    return false;
  }
  const auto candidates = EnemyIdsForFloor(floor);
  const std::string prefix = boss ? "boss:" : "battle:";
  for (const auto& entry : entries) {
    if (entry.compare(0, prefix.size(), prefix) != 0) {
      return false;
    }
    const auto id = entry.substr(prefix.size());
    if (std::find(candidates.begin(), candidates.end(), id) == candidates.end()) {
      return false;
    }
    nodes.push_back({boss ? NodeType::kBoss : NodeType::kBattle, id});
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

bool AreMapNodesConnected(const std::vector<std::vector<MapNode>>& map,
                          int from_floor, int from_index, int to_index) {
  if (FindMapNode(map, from_floor, from_index) == nullptr) {
    return false;
  }

  const MapNode* target = FindMapNode(map, from_floor + 1, to_index);
  return target != nullptr &&
         (target->type == NodeType::kBoss || std::abs(from_index - to_index) <= 1);
}

struct Run::Impl {
  unsigned seed = 0;
  unsigned last_seed = 0;
  int floor = 0;
  int chosen_node = -1;
  std::vector<int> visited;
  int vote_node = -1;
  bool cooperative = false;
  bool chapter_finished = false;
  bool received_reward = false;
  std::vector<RunPlayer> players;
  std::vector<std::vector<MapNode>> map;
  std::vector<std::vector<int>> reward_cards;
  std::vector<LootDrop> loot;

  bool CanRollRewards() const {
    return chosen_node >= 0 && players.size() == (cooperative ? 2u : 1u);
  }

  bool RewardsPending() const {
    return !reward_cards.empty() || !loot.empty();
  }

  void Start(CharacterId host, unsigned requested_seed, bool coop) {
    Impl next;
    next.seed = requested_seed == 0 ? std::max(1u, std::random_device{}())
                                    : requested_seed;
    next.last_seed = next.seed;
    next.cooperative = coop;
    std::mt19937 random(next.seed);
    next.map.reserve(kFloorCount);
    for (int floor_index = 0; floor_index < kFloorCount; ++floor_index) {
      const auto candidates = EnemyIdsForFloor(floor_index);
      // 缺少候选时保留原来的冒险状态，避免启动只有部分楼层的一局。
      if (candidates.empty()) {
        return;
      }

      const bool boss = floor_index == kFloorCount - 1;
      const NodeType type = boss ? NodeType::kBoss : NodeType::kBattle;
      const std::size_t node_count = boss ? 1 : 3;
      std::uniform_int_distribution<std::size_t> pick(0, candidates.size() - 1);
      next.map.emplace_back();
      auto& nodes = next.map.back();
      nodes.reserve(node_count);
      for (std::size_t index = 0; index < node_count; ++index) {
        nodes.push_back({type, candidates[pick(random)]});
      }
    }

    next.players.push_back(MakeRunPlayer(host));
    *this = std::move(next);
  }
};

Run& Run::Get() {
  static Run run;
  return run;
}

Run::Run() : impl_(std::make_unique<Impl>()) {}

Run::~Run() = default;

void Run::NewGame(CharacterId id, unsigned seed) {
  impl_->Start(id, seed, false);
}

void Run::NewCoopGame(CharacterId host, unsigned seed) {
  impl_->Start(host, seed, true);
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
  for (auto& player : impl_->players) {
    std::vector<const RelicDef*> candidates;
    for (const auto& relic : Relics()) {
      if (!relic.id.empty() &&
          (relic.owner == kRelicUniversal ||
           relic.owner == static_cast<int>(player.id))) {
        candidates.push_back(&relic);
      }
    }

    std::string id;
    if (!candidates.empty()) {
      std::uniform_int_distribution<std::size_t> pick(0, candidates.size() - 1);
      id = candidates[pick(random)]->id;
      player.relics.reserve(player.relics.size() + 1);
    }
    drops.push_back({std::move(id)});
  }
  // 先准备界面用的副本，确保所有遗物就绪后再发给玩家。
  auto loot = drops;
  for (std::size_t i = 0; i < drops.size(); ++i) {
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
  return snapshot;
}

bool Run::ApplyReward(const std::string& line) {
  const auto fields = SplitFields(line, '|');
  const std::size_t seats = impl_->cooperative ? 2u : 1u;
  if (fields.size() != 9 || fields[0] != "REWARD" || impl_->chapter_finished ||
      impl_->players.size() != seats) {
    return false;
  }
  // 单机也保留四个空客席字段，避免把错位或截断的双人消息当作单人奖励。
  if (seats == 1 && (!fields[2].empty() || !fields[4].empty() ||
                     !fields[6].empty() || !fields[8].empty())) {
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
  if (impl_->received_reward || impl_->reward_cards.empty()) {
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

  impl_->visited.push_back(impl_->chosen_node);
  impl_->chosen_node = -1;
  impl_->vote_node = -1;
  impl_->reward_cards.clear();
  impl_->loot.clear();
  if (boss_floor()) {
    impl_->chapter_finished = true;
  } else {
    ++impl_->floor;
  }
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
  if (impl_->chapter_finished || impl_->RewardsPending()) {
    return false;
  }
  if (impl_->floor == 0) {
    return FindMapNode(impl_->map, 0, index) != nullptr;
  }

  return AreMapNodesConnected(impl_->map, impl_->floor - 1, arrived_node(),
                              index);
}

void Run::ChooseNode(int index) {
  if (CanEnterNode(index)) {
    impl_->chosen_node = index;
  }
}

const MapNode& Run::CurrentEnemy() const {
  static const MapNode no_enemy{};
  const MapNode* enemy = FindMapNode(impl_->map, impl_->floor, impl_->chosen_node);
  return enemy == nullptr ? no_enemy : *enemy;
}

NodeType Run::current_node_type() const { return CurrentEnemy().type; }

void Run::SetVote(int index) {
  if (index == -1 || CanEnterNode(index)) {
    impl_->vote_node = index;
  }
}

int Run::vote_node() const { return impl_->vote_node; }

std::string Run::SerializeMap() const {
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
      snapshot += node.type == NodeType::kBoss ? "boss:" : "battle:";
      snapshot += node.enemy_id;
    }
  }
  for (const auto& player : impl_->players) {
    snapshot += '|' + player.name + ';' + std::to_string(player.hp) + ';' +
                std::to_string(player.max_hp);
  }
  return snapshot;
}

bool Run::ApplyMap(const std::string& line) {
  constexpr std::size_t kFirstPlayer = 5 + kFloorCount;
  const auto fields = SplitFields(line, '|');
  if ((fields.size() != kFirstPlayer + 1 && fields.size() != kFirstPlayer + 2) ||
      fields[0] != "MAP" || line.find_first_of("\r\n\0", 0, 3) != std::string::npos) {
    return false;
  }

  Impl next;
  int arrived = -1;
  if (!ParseNumber(fields[1], next.floor) || next.floor >= kFloorCount ||
      !ParseNumber(fields[2], next.seed) || next.seed == 0 ||
      !ParseNodeIndex(fields[3], next.vote_node) || !ParseNodeIndex(fields[4], arrived)) {
    return false;
  }
  next.last_seed = next.seed;
  next.map.resize(kFloorCount);
  for (int f = 0; f < kFloorCount; ++f) {
    if (!ParseFloor(fields[5 + f], f, next.map[f])) {
      return false;
    }
  }

  if (next.floor == 0 ? arrived != -1 : !FindMapNode(next.map, next.floor - 1, arrived)) {
    return false;
  }
  if (next.vote_node != -1) {
    const bool reachable = next.floor == 0
        ? FindMapNode(next.map, 0, next.vote_node) != nullptr
        : AreMapNodesConnected(next.map, next.floor - 1, arrived, next.vote_node);
    if (!reachable) {
      return false;
    }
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
    if (parts.size() != 3 || parts[0].empty()) {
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
    player.name = parts[0];
    if (!ParseNumber(parts[1], player.hp) || !ParseNumber(parts[2], player.max_hp) ||
        player.max_hp == 0 || player.hp > player.max_hp) {
      return false;
    }
    next.players.push_back(std::move(player));
  }

  // 整条消息通过校验后再替换，同时清掉上一战的选择和待领奖状态。
  *impl_ = std::move(next);
  return true;
}

}  // namespace core
