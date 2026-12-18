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
    if (network_.mode() == net::MapNet::Mode::kHost) {
      network_.Poll();
      return;
    }

    // MapNet::Poll 会读空队列。客户端在 BATTLE 处交接，给战斗场景留下首条 STATE。
    std::string line;
    while (net::NetSession::Get().Poll(&line)) {
      if (line.rfind("MAP|", 0) == 0 && Run::Get().ApplyMap(line)) {
        ShowMap();
      } else if (ready_ && line == "BATTLE|0") {
        EnterBattle();
        return;
      }
    }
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
