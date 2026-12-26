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

// 四层集成版没有房间编号。新版地图重开同一种子时也会分配新编号。
unsigned long long CurrentTicket() {
#if __has_include("world/NodeProtocol.h")
  return Run::Get().room_ticket();
#else
  return 0;
#endif
}

Scene* Reward(const MenuFactory& menu) {
  auto& run = Run::Get();
  const auto offers = run.EnsureReward();
  const auto players = run.MakeSetups();
  const auto& loot = run.last_loot();
  if (players.empty() || offers.size() != players.size() ||
      players.size() != (menu ? 2u : 1u)) {
    auto retry = Scene::create();
    uiutil::MakeLabel(retry, "奖励数据未就绪", 22, {480, 370});
    uiutil::MakeButton(retry, "重新读取", {480, 270}, [menu] { Replace(Reward(menu)); }, 20);
    return retry;
  }
  const string relic = loot.empty() ? "" : loot[0].relic;
  if (!menu) {
    const auto ticket = CurrentTicket();
    const int floor = run.floor();
    string hint;
#if __has_include("world/NodeProtocol.h")
    if (run.current_node_type() == room::kElite) {
      hint = relic.empty() ? "精英战胜利 · 遗物已集齐，已发放替代铜钱" :
                             "精英战胜利 · 铜钱与遗物已入账";
    } else {
      hint = "普通战胜利 · 铜钱已入账";
    }
#endif
    return uiutil::CreateRewardScene(players[0].deck, offers[0], relic,
        [ticket, floor](int choice) {
          auto& current = Run::Get();
          if (ticket != CurrentTicket() || current.floor() != floor) return;
          current.TakeReward(choice, -1);
          if (current.floor() == floor) return;
          Replace(CreateAdventureMap());
        }, hint);
  }

  auto choices = std::make_shared<Choices>();
  auto scene = uiutil::CreateRewardScene(players[0].deck, offers[0], relic,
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
    // 新地图先锁定节点。创建失败要先撤销选点，再重建操作界面。
#if __has_include("world/NodeProtocol.h")
    Run::Get().CancelFailedBattleStart();
#endif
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

// 旧菜单的投票入口也使用 B 的路线校验，跨层连接由地图定义。
Scene* ClientMap(const string& line, const MenuFactory& menu) {
  auto& run = Run::Get();
  if (!run.ApplyMap(line)) return nullptr;
  const auto players = run.MakeSetups();
  if (players.size() != 2) return nullptr;
  const int floor = run.floor();
  const auto& nodes = run.map()[floor];
  auto scene = Waiting("第 " + to_string(floor + 1) + " 层    推荐路线");
  for (int i = 0; i < 2; ++i) {
    const auto& player = players[i];
    uiutil::MakeLabel(scene, player.name + "    生命 " + to_string(player.hp) +
                      " / " + to_string(player.max_hp),
                      19, {300.f + 360 * i, 488});
  }
  for (int i = 0; i < static_cast<int>(nodes.size()); ++i) {
    const auto& enemy = GetEnemy(nodes[i].enemy_id);
    string name = to_string(i + 1) + "    " + enemy.name;
    if (run.vote_node() == i) name += "    已推荐";
    auto button = uiutil::MakeButton(scene, name, {480, 390.f - 80 * i}, [i] {
      net::MapNet vote;
      vote.SetMode(net::MapNet::Mode::kClient);
      vote.SendVote(i);
    }, 22);
    button->setEnabled(run.CanEnterNode(i));
  }
  uiutil::MakeLabel(scene, "点击节点推荐路线，等待主机选定", 18, {480, 86});
  Listen(scene, floor, menu);
  return scene;
}

Scene* ClientReward(const vector<string>& fields, int floor, const MenuFactory& menu) {
  vector<int> offers;
  vector<int> deck;
  // [C集成-11] C（刘建韬）：兼容末尾追加主/客铜钱的 11 段奖励行，字段位置保持不变。
  if ((fields.size() != 9 && fields.size() != 11) ||
      !wire::Cards(fields[2], offers) || offers.size() > 3 ||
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
  if (line.find("MAP|") == 0) return ClientMap(line, menu);
  const auto fields = wire::Split(line, '|');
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
