#include "MapScene.h"

#include <cstdlib>
#include <random>
#include <string>

#include "MapSceneInternal.h"
#include "Run.h"

#include "network/MapNet.h"
#include "network/NetSession.h"

namespace core {
namespace {

// [C集成-11] C（刘建韬）：对手掉线后等待 ROOM_STATE 的兜底时间；对手在线时不算超时。
constexpr float kRoomStateTimeoutSeconds = 4.0f;

class NetworkMapScene final : public MapSceneBase {
 public:
  CREATE_FUNC(NetworkMapScene);

  void Connect(bool host, const std::function<void()>& enter_battle) {
    Setup(enter_battle, !host);
    network_.SetMode(host ? net::MapNet::Mode::kHost : net::MapNet::Mode::kClient);
    // [C集成-07] C（刘建韬）：双方都只推荐，主机不再单独决定路线。
    network_.SetVoteHandler([this](int index) {
      if (!Run::Get().CanEnterNode(index)) return;
      if (network_.mode() == net::MapNet::Mode::kHost) {
        client_vote_ = index;
      } else {
        host_vote_ = index;
      }
      Run::Get().SetVote(index);
      Render();
      MaybeResolve();
    });
    if (host) {
      network_.BroadcastMap(Run::Get().SerializeMap());
    } else {
      // [C集成-06] C（刘建韬）：BATTLE/MAP 由 C 的 MapNet 分发，地图不再直接读 NetSession。
      network_.SetMapHandler([this](const std::string& line) {
        // [C集成-07] C（刘建韬）：房间打开期间收到的 MAP 会覆盖 chosen_node/event，直接忽略。
        if (Run::Get().room_ticket() != 0) return;
        if (Run::Get().ApplyMap(line)) ShowMap();
      });
      network_.SetBattleHandler([this]() {
        if (ready_) EnterBattle();
      });
    }
  }

  void ShowMap() {
    ready_ = true;
    Render();
  }

  void update(float delta) override {
    if (network_.mode() == net::MapNet::Mode::kHost) {
      // [C集成-11] C（刘建韬）：房间节点（商店、事件、休息）走同一套离开流程。
      // 客户端在线时可能仍在房间内操作，主机必须等它发 ROOM_STATE 再广播下一层 MAP；
      // 只有对手掉线后才用 4 秒兜底，避免主机先离开就按旧状态推进。
      std::string line;
      while (net::NetSession::Get().TakeIf("ROOM_STATE|", &line)) {
        if (!Run::Get().ApplyPlayerState(line)) continue;
        waiting_room_state_ = false;
        room_wait_ = 0.0f;
        network_.BroadcastMap(Run::Get().SerializeMap());
      }
      if (waiting_room_state_) {
        if (!net::NetSession::Get().PeerOnline()) {
          room_wait_ += delta;
          if (room_wait_ >= kRoomStateTimeoutSeconds) {
            waiting_room_state_ = false;
            room_wait_ = 0.0f;
            network_.BroadcastMap(Run::Get().SerializeMap());
          }
        } else {
          room_wait_ = 0.0f;
        }
      }
    }
    network_.Poll();
  }

 private:
  // [C集成-07] C（刘建韬）：房间双方各自结算，主机收齐客户端状态后再同步地图。
  // [C集成-11] C（刘建韬）：客户端离店时先发 ROOM_STATE 再恢复地图 update；主机离店只开始等待，
  // 不再因为上一轮残留的 room_state_ready_ 标志立即广播旧状态。
  void OnRoomClosed() override {
    if (network_.mode() == net::MapNet::Mode::kClient) {
      const std::string state = Run::Get().SerializePlayerState(1);
      net::NetSession::Get().Send(state);
    } else {
      waiting_room_state_ = true;
      room_wait_ = 0.0f;
    }
    host_vote_ = client_vote_ = -1;
    resolved_ = false;
  }

  // [C集成-07] C（刘建韬）：双方各自推荐，推荐相同直接进入，不同则用同一套种子随机。
  void Select(int index) override {
    if (resolved_ || !Run::Get().CanEnterNode(index)) return;
    const bool host = network_.mode() == net::MapNet::Mode::kHost;
    if (host) {
      if (host_vote_ >= 0) return;
      host_vote_ = index;
    } else {
      if (!ready_ || client_vote_ >= 0) return;
      client_vote_ = index;
    }
    Run::Get().SetVote(index);
    network_.SendVote(index);
    Render();
    MaybeResolve();
  }

  // [C集成-07] C（刘建韬）：双方推荐相同就进入；不同则用同一套种子规则随机选一个。
  void MaybeResolve() {
    if (resolved_ || host_vote_ < 0 || client_vote_ < 0) return;
    auto& run = Run::Get();
    int host = run.CanEnterNode(host_vote_) ? host_vote_ : -1;
    int client = run.CanEnterNode(client_vote_) ? client_vote_ : -1;
    if (host < 0) host_vote_ = -1;
    if (client < 0) client_vote_ = -1;
    if (host < 0 && client < 0) return;

    int chosen = host >= 0 ? host : client;
    if (host >= 0 && client >= 0) {
      if (host == client) {
        chosen = host;
      } else {
        std::seed_seq salt{run.seed(), static_cast<unsigned>(run.floor()), 0x564f5445u};
        std::mt19937 rng(salt);
        chosen = (rng() & 1u) ? host : client;
      }
    }
    resolved_ = true;
    run.SetVote(chosen);
    Render();
    EnterChosen(chosen);
  }

  // [C集成-07] C（刘建韬）：房间双方各自打开；战斗由主机开战，客户端等 BATTLE。
  void EnterChosen(int index) {
    auto& run = Run::Get();
    const auto type = run.map()[run.floor()][index].type;
    const bool room = type == room::kShop || type == room::kEvent || type == room::kRest;
    const bool host = network_.mode() == net::MapNet::Mode::kHost;
    if (room) {
      const int seat = host ? 0 : 1;
      if (!OpenRoom(index, seat)) {
        // 房间没打开时清掉推荐状态，避免双方永远停在推荐阶段。
        resolved_ = false;
        host_vote_ = client_vote_ = -1;
        run.SetVote(-1);
      }
    } else if (host) {
      EnterBattleNode(index);
    }
    // 客户端战斗节点等主机的 BATTLE 消息，不本地开战。
  }

  net::MapNet network_;
  bool ready_ = false;
  int host_vote_ = -1;
  int client_vote_ = -1;
  bool resolved_ = false;
  bool waiting_room_state_ = false;
  float room_wait_ = 0.0f;
};

}  // namespace

cocos2d::Scene* CreateMapScene(bool host, const std::function<void()>& enter_battle) {
  auto scene = NetworkMapScene::create();
  if (scene) scene->Connect(host, enter_battle);
  return scene;
}

cocos2d::Scene* CreateSyncedClientMap(const std::function<void()>& enter_battle) {
  auto scene = NetworkMapScene::create();
  if (scene) {
    scene->Connect(false, enter_battle);
    scene->ShowMap();
  }
  return scene;
}

}  // namespace core
