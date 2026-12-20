#include "MenuScenes.h"

#include <memory>
#include <string>

#include "MapScene.h"
#include "MapSceneInternal.h"

#include "RunInternal.h"
#include "content/BattleFlow.h"
#include "content/BattleScene.h"
#include "framework/Gallery.h"
#include "framework/MainMenu.h"
#include "framework/RewardScene.h"
#include "framework/SceneUtil.h"
#include "network/LobbyScene.h"
#include "network/NetSession.h"
#include "network/RewardNet.h"

namespace MenuScenes {
namespace {

using cocos2d::Director;
using cocos2d::Scene;
using core::Run;

void Replace(Scene* scene) {
  Director::getInstance()->replaceScene(scene);
}

Scene* Result(bool won) {
  return uiutil::CreateResultScene(won, won ? "已击败首领" : "队伍已倒下",
      "本局种子  " + std::to_string(Run::Get().last_seed()), "", [] {
        net::NetSession::Get().Close();
        Run::Get().Reset();
        Replace(createScene());
      });
}

Scene* HostMap();

// -1 是跳过，不能同时表示尚未选择。
constexpr int kPending = -2;
struct Choices {
  int host = kPending;
  int client = kPending;
};

void FinishHostBattle(bool won) {
  auto& run = Run::Get();
  const unsigned seed = run.last_seed();
  if (!won || run.boss_floor()) {
    // [C集成-07] C（刘建韬）：战败或首领层由主机广播结算；结算页每秒重发一次，
    // 避免单次消息丢失或客户端重连导致它一直停在“等待主机继续”。
    auto resend = std::make_shared<net::RewardNet>();
    resend->SetMode(net::RewardNet::Mode::kHost);
    resend->BroadcastResult(won, seed);
    auto scene = Result(won);
    scene->schedule([resend, won, seed](float) { resend->BroadcastResult(won, seed); },
                    1.0f, "host_result_resend");
    Replace(scene);
    return;
  }

  net::RewardNet rewards;
  rewards.SetMode(net::RewardNet::Mode::kHost);

  // A 的战斗场景已写回血量并生成奖励，只有主机收齐两份选择后才能推进。
  const auto offers = run.EnsureReward();
  auto choices = std::make_shared<Choices>();
  auto scene = uiutil::CreateRewardScene(run.MakeSetups()[0].deck, offers[0],
      run.last_loot()[0].relic, [choices](int index) {
        if (choices->host == kPending) choices->host = index;
      });
  const int count = static_cast<int>(offers[1].size());
  rewards.SetChoiceHandler([choices, count](int index) {
    if (choices->client == kPending && index >= -1 && index < count) {
      choices->client = index;
    }
  });
  rewards.BroadcastReward(run.SerializeReward());
  scene->schedule([choices, rewards](float) mutable {
    rewards.Poll();
    if (choices->host == kPending || choices->client == kPending) return;
    Run::Get().TakeReward(choices->host, choices->client);
    Replace(HostMap());
  }, "host_reward");
  Replace(scene);
}

Scene* HostMap() {
  return core::CreateMapScene(true, [] {
    auto battle = core::CreateHostBattleScene(FinishHostBattle);
    if (!battle) {
      Run::Get().CancelFailedBattleStart();
      auto retry = HostMap();
      uiutil::MakeLabel(retry, "无法开战，请检查角色、牌组和敌人", 18, {480, 100});
      Replace(retry);
      return;
    }
    Replace(battle);
  });
}

void WaitForBattle();

void ClientPage(const std::string& line) {
  auto& run = Run::Get();
  if (line.rfind("RESULT|", 0) == 0) {
    // [C集成-07] C（刘建韬）：结算以主机消息为准，不再因种子不一致丢弃。
    const bool win = line.size() > 7 && line[7] == '1';
    Replace(Result(win));
    return;
  }
  if (run.players().size() != 2 || !run.ApplyReward(line)) return;

  auto scene = uiutil::CreateRewardScene(run.MakeSetups()[1].deck, run.EnsureReward()[1],
      run.last_loot()[1].relic, [](int index) {
        net::RewardNet rewards;
        rewards.SetMode(net::RewardNet::Mode::kClient);
        rewards.SendChoice(index);
      });
  // [C集成-06] C（刘建韬）：只取奖励阶段消息，MAP 留给下一层地图。
  scene->schedule([](float) {
    std::string message;
    while (net::NetSession::Get().TakeIf("MAP|", &message)) {
      if (Run::Get().ApplyMap(message)) {
        uiutil::ClearRewardChoice();
        Replace(core::CreateSyncedClientMap(WaitForBattle));
        return;
      }
    }
    while (net::NetSession::Get().TakeIf("REWARD|", &message) ||
           net::NetSession::Get().TakeIf("RESULT|", &message)) {
      // 重连时 D 的奖励页会按本轮已确认的下标重发选择。
      ClientPage(message);
      return;
    }
  }, "client_reward");
  Replace(scene);
}

void WaitForBattle() {
  uiutil::ClearRewardChoice();
  auto scene = Scene::create();
  uiutil::MakeLabel(scene, "等待主机同步战斗", 22, {480, 320});
  // [C集成-06] C（刘建韬）：地图已消费 BATTLE，这里只取第一条 STATE 交给 A。
  scene->schedule([](float) {
    std::string line;
    while (net::NetSession::Get().TakeIf("STATE ", &line)) {
      auto battle = core::CreateClientBattleScene(line.substr(6), Run::Get().floor(),
                                                   ClientPage);
      if (!battle) continue;
      Replace(battle);
      return;
    }
    while (net::NetSession::Get().TakeIf("REWARD|", &line) ||
           net::NetSession::Get().TakeIf("RESULT|", &line)) {
      ClientPage(line);
      return;
    }
  }, "first_battle_state");
  Replace(scene);
}

void OpenLobby() {
  Run::Get().Reset();
  uiutil::ClearRewardChoice();
  // 大厅负责 NewCoopGame 和双方选角。客户端从第一条 MAP 恢复本局。
  LobbyScene::SetNavigation(createScene, HostMap, [] {
    return core::CreateMapScene(false, WaitForBattle);
  });
  Replace(LobbyScene::createScene());
}

}  // namespace

cocos2d::Scene* createScene() {
  return CreateMainMenu(
      [] { Director::getInstance()->pushScene(uiutil::CreateCardGallery()); },
      [](core::CharacterId) {
        // D 的选角页已经调用 NewGame。复用 A 的单机流程，结算后弹回原菜单。
        Replace(core::CreateAdventureMap());
      },
      [] { Director::getInstance()->pushScene(uiutil::CreateRelicGallery()); },
      OpenLobby);
}

}  // namespace MenuScenes
