#include "BattleFlow.h"

#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "BattleScene.h"
#include "BattleWire.h"
#include "Content.h"
#include "framework/MainMenu.h"
#include "framework/RewardScene.h"
#include "framework/SceneUtil.h"
#include "network/LobbyScene.h"
#include "network/MapNet.h"
#include "network/NetSession.h"
#include "network/RewardNet.h"
#include "world/MapScene.h"
#include "world/Run.h"

namespace core {
namespace {
using namespace cocos2d;
using std::string;
using std::to_string;
using std::vector;
using MenuFactory = LobbyScene::SceneFactory;

void Replace(Scene* scene) {
  Director::getInstance()->replaceScene(scene);
}

Scene* Result(bool won, unsigned seed, const MenuFactory& menu) {
  return uiutil::CreateResultScene(won, won ? "已击败首领" : "队伍已倒下",
      "本局种子  " + to_string(seed), "", [menu] {
        Run::Get().Reset();
        if (menu) {
          net::NetSession::Get().Close();
          Replace(menu());
        } else {
          Director::getInstance()->popScene();
        }
      });
}

Scene* Map(const MenuFactory& menu);

// -1 已经表示跳过，双方都明确选择后才由主机推进。
struct Choices {
  int host = -2;
  int client = -2;
};

Scene* Reward(const MenuFactory& menu) {
  auto& run = Run::Get();
  const auto offers = run.EnsureReward();
  const auto players = run.MakeSetups();
  if (!menu) {
    return uiutil::CreateRewardScene(players[0].deck, offers[0], run.last_loot()[0].relic,
        [](int choice) {
          Run::Get().TakeReward(choice, -1);
          Replace(CreateAdventureMap());
        });
  }

  auto choices = std::make_shared<Choices>();
  auto scene = uiutil::CreateRewardScene(players[0].deck, offers[0], run.last_loot()[0].relic,
      [choices](int choice) {
        if (choices->host == -2) choices->host = choice;
      });
  auto status = uiutil::MakeLabel(scene, "", 17, {480, 161});
  net::RewardNet rewards;
  rewards.SetMode(net::RewardNet::Mode::kHost);
  rewards.BroadcastReward(run.SerializeReward());
  const int count = static_cast<int>(offers[1].size());
  rewards.SetChoiceHandler([choices, count](int index) {
    if (choices->client == -2 && index >= -1 && index < count) choices->client = index;
  });
  scene->schedule([choices, rewards, status, menu](float) mutable {
    rewards.Poll();
    if (choices->host == -2) return;
    if (choices->client == -2) {
      status->setString("已选择，等待队友");
      return;
    }
    Run::Get().TakeReward(choices->host, choices->client);
    Replace(Map(menu));
  }, "wait_for_choices");
  return scene;
}

void Finish(bool won, const MenuFactory& menu) {
  auto& run = Run::Get();
  if (won && !run.boss_floor()) {
    Replace(Reward(menu));
    return;
  }
  if (menu) {
    net::RewardNet result;
    result.SetMode(net::RewardNet::Mode::kHost);
    result.BroadcastResult(won, run.last_seed());
  }
  Replace(Result(won, run.last_seed(), menu));
}

Scene* Map(const MenuFactory& menu) {
  auto scene = CreateMapScene([menu] {
    auto finish = [menu](bool won) { Finish(won, menu); };
    auto battle = menu ? CreateHostBattleScene(finish) : CreateBattleScene(finish);
    if (battle) {
      Replace(battle);
      return;
    }
    // 地图在选点后会锁定按钮，创建失败时需要恢复可交互的地图。
    auto retry = Map(menu);
    uiutil::MakeLabel(retry, "无法开战，请检查角色、牌组和敌人", 18, {480, 100});
    Replace(retry);
  });
  if (!menu) return scene;

  net::MapNet map;
  map.SetMode(net::MapNet::Mode::kHost);
  map.BroadcastMap(Run::Get().SerializeMap());
  map.SetVoteHandler([](int index) {
    if (Run::Get().CanEnterNode(index)) Run::Get().SetVote(index);
  });
  scene->schedule([menu, map](float) mutable {
    if (Run::Get().chosen_node() >= 0) return;
    const int old_vote = Run::Get().vote_node();
    map.Poll();
    if (Run::Get().vote_node() != old_vote) Replace(Map(menu));
  }, "receive_votes");
  return scene;
}

Scene* Waiting(const string& message) {
  auto scene = Scene::create();
  uiutil::MakePanel(scene, {960, 640}, {480, 320}, {12, 24, 41, 255});
  uiutil::MakeLabel(scene, message, 23, {480, 564});
  return scene;
}

void Listen(Scene* scene, int floor, const MenuFactory& menu);

// B 的地图入口会直接 ChooseNode。客户端只展示 MAP 给出的当前层并发送投票。
Scene* ClientMap(const vector<string>& fields, const MenuFactory& menu) {
  int floor = 0;
  if (fields.size() < 8 || !wire::Number(fields[1], floor) ||
      static_cast<std::size_t>(floor) >= fields.size() - 7) return nullptr;
  const auto nodes = wire::Split(fields[5 + floor], ',');
  if (nodes.empty() || nodes.size() > 3) return nullptr;
  int previous = -1;
  if (fields[4] != "-1" && !wire::Number(fields[4], previous)) return nullptr;
  auto scene = Waiting("第 " + to_string(floor + 1) + " 层    推荐路线");
  for (int i = 0; i < 2; ++i) {
    const auto player = wire::Split(fields[fields.size() - 2 + i], ';');
    if (player.size() != 3) return nullptr;
    uiutil::MakeLabel(scene, player[0] + "    生命 " + player[1] + " / " + player[2],
                      19, {300.f + 360 * i, 488});
  }
  for (int i = 0; i < static_cast<int>(nodes.size()); ++i) {
    const auto node = wire::Split(nodes[i], ':');
    if (node.size() != 2) return nullptr;
    const auto& enemy = GetEnemy(node[1]);
    const bool active = previous < 0 || node[0] == "boss" || std::abs(previous - i) <= 1;
    string name = to_string(i + 1) + "    " + enemy.name;
    if (fields[3] == to_string(i)) name += "    已推荐";
    auto button = uiutil::MakeButton(scene, name, {480, 385.f - 94 * i}, [i] {
      net::MapNet vote;
      vote.SetMode(net::MapNet::Mode::kClient);
      vote.SendVote(i);
    }, 22);
    button->setEnabled(active);
  }
  uiutil::MakeLabel(scene, "点击节点推荐路线，等待主机选定", 18, {480, 86});
  Listen(scene, floor, menu);
  return scene;
}

Scene* ClientReward(const vector<string>& fields, int floor, const MenuFactory& menu) {
  vector<int> offers;
  vector<int> deck;
  if (fields.size() != 9 || !wire::Cards(fields[2], offers) || offers.size() > 3 ||
      !wire::Cards(fields[6], deck)) return nullptr;
  auto scene = uiutil::CreateRewardScene(deck, offers, fields[4], [floor, menu](int choice) {
    net::RewardNet rewards;
    rewards.SetMode(net::RewardNet::Mode::kClient);
    rewards.SendChoice(choice);
    auto waiting = Waiting("已选择，等待主机进入下一层");
    Listen(waiting, floor, menu);
    Replace(waiting);
  });
  Listen(scene, floor, menu);
  return scene;
}

Scene* ClientPage(const string& line, int floor, const MenuFactory& menu) {
  if (line.find("STATE ") == 0) {
    return CreateClientBattleScene(line.substr(6), floor, [floor, menu](const string& message) {
      auto page = ClientPage(message, floor, menu);
      if (page) Replace(page);
    });
  }
  const auto fields = wire::Split(line, '|');
  if (fields[0] == "MAP") return ClientMap(fields, menu);
  if (fields[0] == "REWARD") return ClientReward(fields, floor, menu);
  if (fields[0] == "RESULT" && fields.size() == 3 &&
      (fields[1] == "0" || fields[1] == "1") && !fields[2].empty() &&
      fields[2].find_first_not_of("0123456789") == string::npos) {
    return Result(fields[1] == "1", std::strtoul(fields[2].c_str(), nullptr, 10), menu);
  }
  return nullptr;
}

void Listen(Scene* scene, int floor, const MenuFactory& menu) {
  scene->schedule([floor, menu](float) {
    string line;
    while (net::NetSession::Get().Poll(&line)) {
      // BATTLE 只作通知，等首条 STATE 到达后再绘制手牌。
      auto page = ClientPage(line, floor, menu);
      if (page) {
        Replace(page);
        return;
      }
    }
  }, "receive_page");
}
}  // namespace

cocos2d::Scene* CreateAdventureMap() {
  return Map({});
}

cocos2d::Scene* CreateAdventureMenu(const std::function<void()>& practice,
                                    const std::function<void()>& relic_demo) {
  auto solo = [](CharacterId) {
    // D 的选人页已经调用 NewGame，重复开局会改变种子。
    Replace(CreateAdventureMap());
  };
  auto lobby = [practice, relic_demo] {
    auto menu = [practice, relic_demo] { return CreateAdventureMenu(practice, relic_demo); };
    LobbyScene::SetNavigation(menu, [menu] { return Map(menu); }, [menu] {
      auto scene = Waiting("等待主机同步地图");
      Listen(scene, 0, menu);
      return scene;
    });
    Replace(LobbyScene::createScene());
  };
  return CreateMainMenu(practice, solo, relic_demo, lobby);
}

}  // namespace core
