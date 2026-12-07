#include "Run.h"

#include <algorithm>
#include <cstddef>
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

}  // namespace

struct Run::Impl {
  unsigned seed = 0;
  unsigned last_seed = 0;
  int floor = 0;
  bool cooperative = false;
  std::vector<RunPlayer> players;

  void Start(CharacterId host, unsigned requested_seed, bool coop) {
    Impl next;
    next.seed = requested_seed == 0 ? std::max(1u, std::random_device{}())
                                    : requested_seed;
    next.last_seed = next.seed;
    next.cooperative = coop;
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

const std::vector<RunPlayer>& Run::players() const { return impl_->players; }

}  // namespace core
