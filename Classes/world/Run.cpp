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
  int arrived_node = -1;
  bool cooperative = false;
  std::vector<RunPlayer> players;
  std::vector<std::vector<MapNode>> map;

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
  if (players.empty() || player_index < 0 || player_index >= seat_count) {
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

int Run::chosen_node() const { return impl_->chosen_node; }

int Run::arrived_node() const { return impl_->arrived_node; }

bool Run::CanEnterNode(int index) const {
  if (impl_->floor == 0) {
    return FindMapNode(impl_->map, 0, index) != nullptr;
  }

  return AreMapNodesConnected(impl_->map, impl_->floor - 1, impl_->arrived_node,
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

}  // namespace core
