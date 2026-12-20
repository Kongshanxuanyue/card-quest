#include "MapScene.h"

#include "MapSceneInternal.h"
#include "Run.h"
#include "network/MapNet.h"
#include "network/NetSession.h"

namespace core {
namespace {

class NetworkMapScene final : public MapSceneBase {
 public:
  CREATE_FUNC(NetworkMapScene);

  void Connect(bool host, const std::function<void()>& enter_battle) {
    Setup(enter_battle, !host);
    network_.SetMode(host ? net::MapNet::Mode::kHost : net::MapNet::Mode::kClient);
    if (host) {
      network_.SetVoteHandler([this](int index) {
        auto& run = Run::Get();
        if (run.vote_node() == index || !run.CanEnterNode(index)) return;
        run.SetVote(index);
        network_.BroadcastMap(run.SerializeMap());
        Render();
      });
      network_.BroadcastMap(Run::Get().SerializeMap());
    } else {
      // [C集成-06] C（刘建韬）：BATTLE/MAP 由 C 的 MapNet 分发，地图不再直接读 NetSession。
      network_.SetMapHandler([this](const std::string& line) {
        if (Run::Get().ApplyMap(line)) ShowMap();
      });
      network_.SetBattleHandler([this]() {
        if (ready_) EnterBattle();
      });
    }
    scheduleUpdate();
  }

  void ShowMap() {
    ready_ = true;
    Render();
  }

  void onExit() override {
    unscheduleUpdate();
    network_.Reset();
    MapSceneBase::onExit();
  }

  void update(float) override {
    // [C集成-06] C（刘建韬）：主机和客户端都只通过 MapNet 消费地图阶段消息，
    // 后续阶段的 STATE/REWARD 留在队列里交给下一个场景。
    network_.Poll();
  }

 private:
  void Select(int index) override {
    if (network_.mode() == net::MapNet::Mode::kClient) {
      if (ready_ && Run::Get().CanEnterNode(index)) network_.SendVote(index);
    } else {
      MapSceneBase::Select(index);
    }
  }

  net::MapNet network_;
  bool ready_ = false;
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
