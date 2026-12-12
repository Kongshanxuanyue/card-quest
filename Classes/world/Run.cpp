#include "Run.h"

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <random>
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
    auto cards = RewardCardIds(player.id);
    std::sort(cards.begin(), cards.end());
    cards.erase(std::unique(cards.begin(), cards.end()), cards.end());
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

void Run::TakeReward(int host_index, int client_index) {
  if (impl_->reward_cards.empty()) {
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

}  // namespace core
