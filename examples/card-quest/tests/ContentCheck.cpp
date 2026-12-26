#include <algorithm>
#include <cstdio>
#include <set>
#include <string>
#include <vector>

#include "Battle.h"
#include "BattleInternal.h"
#include "content/Content.h"
#include "content/ContentInternal.h"
#include "platform/CCFileUtils.h"
#include "world/RunInternal.h"
#include "world/Shop.h"

namespace {
int failures = 0;
int coin_errors = 0;

void Check(bool ok, const char* message) {
  if (ok) return;
  if (++failures <= 8) std::printf("FAIL %s\n", message);
}

// 每张入池卡都交给战斗对象实际打出，避免图鉴文字和可用效果脱节。
void CheckCards(const core::CharacterDef& role) {
  using namespace core;
  const auto pool = RewardCardIds(role.id);
  const bool warrior = role.id == CharacterId::kWarrior;
  const std::vector<int> starter = warrior ? std::vector<int>{1, 1, 1, 1, 2, 2, 2, 2, 3, 3}
                                           : std::vector<int>{7, 7, 7, 8, 8, 8, 9, 9, 9, 10};
  Check(role.deck == starter, "starting deck by character");
  const std::set<int> expected = warrior ? std::set<int>{3, 4, 5, 6, 16, 18, 19, 20}
                                         : std::set<int>{8, 9, 10, 11, 12, 13, 14, 15, 17};
  std::set<int> playable(pool.begin(), pool.end());
  Check(playable == expected, "reward pool by character");
  if (warrior) {
    Check(GetCard(5).retain_block && GetCard(6).strength == 2 && GetCard(16).vulnerable == 2, "warden effects");
  }
  Check(playable.size() == pool.size(), "duplicate reward");
  playable.insert(role.deck.begin(), role.deck.end());
  for (int id : playable) {
    Battle battle;
    battle.Setup({{role.id, role.name, 50, 50, {id}, {}}}, "slime", 41);
    battle.Start();
    std::string error;
    Check(battle.PlayCard(0, 0, &error), "unplayable card in pool");
  }
  const auto ids = CharacterCardIds(role.id);
  Check(ids.size() == 10, "gallery size");
  for (int id : ids) {
    const auto& card = GetCard(id);
    const auto text = CardEffectText(card);
    Check(card.id == id && !text.empty(), "catalog entry");
    Check(IsPlayableCard(id) && playable.count(id) != 0, "gallery membership");
    Check(FindShopCard(card.name) == &card &&
          FindShopCard(card.name + " · " + std::to_string(card.cost) + " 费") == &card &&
          FindShopCard("购买「" + card.name + "」") == &card &&
          FindShopCard("移除「" + card.name + "」") == &card, "room card title");
    if (card.retain_block) Check(text.find("保留") != std::string::npos, "retain block text");
    if (card.strength) Check(text.find("力量") != std::string::npos, "strength text");
    if (card.vulnerable) Check(text.find("易伤") != std::string::npos, "vulnerable text");
    if (card.energy) Check(text.find("能量") != std::string::npos, "energy text");
    if (card.hits > 1) Check(text.find("连击") != std::string::npos, "multiple hits text");
    if (card.consume_poison) Check(text.find("毒层") != std::string::npos, "catalyst text");
  }
}

// 验证无效牌拦截和两名角色的组合出牌。
void CheckCardMechanics() {
  using namespace core;
  Battle invalid;
  invalid.Setup({{CharacterId::kPoisoner, "雾药师", 50, 50, {999}, {}}}, "slime", 12);
  invalid.Start();
  std::string error;
  const auto before = invalid.Serialize();
  Check(!invalid.PlayCard(0, 0, &error) && before == invalid.Serialize(), "invalid card must not play");
  Battle client;
  Check(!client.ApplySnapshot(before), "invalid card in hand snapshot");

  auto play_id = [](Battle& b, int id) {
    const auto& hand = b.GetPlayer(0)->hand();
    for (int i = 0; i < static_cast<int>(hand.size()); ++i) {
      if (hand[i] == id) return b.PlayCard(0, i, nullptr);
    }
    return false;
  };

  Check(GetCard(13).type == CardType::kSkill && GetCard(15).type == CardType::kSkill &&
        GetCard(14).type == CardType::kAttack && GetCard(16).type == CardType::kAttack &&
        GetCard(17).type == CardType::kAttack, "card types for mirror intent");
  Check(RewardDirectionText(13).find("抽牌") != std::string::npos &&
        RewardDirectionText(15).find("盾") != std::string::npos, "poison reward labels");

  // 六张牌首抽五张，两种牌都在手，牌堆刚好留一张给续毒抽取。
  Battle poison;
  poison.Setup({{CharacterId::kPoisoner, "雾药师", 50, 50, {13, 13, 13, 15, 15, 15}, {}}}, "slime", 41);
  poison.Start();
  const auto* player = poison.GetPlayer(0);
  Check(play_id(poison, 13) && player->hand().size() == 5 && player->DrawPileCount() == 0 &&
        player->energy() == 2 && poison.GetEnemy()->poison() == 2, "poison and draw");
  Check(play_id(poison, 15) && player->block() == 5 && player->energy() == 1 &&
        poison.GetEnemy()->poison() == 4, "poison and block");

  Battle warden;
  warden.Setup({{CharacterId::kWarrior, "守钟人", 50, 50, {16, 1}, {}}}, "slime", 41);
  warden.Start();
  Check(play_id(warden, 16) && warden.GetEnemy()->vulnerable() == 2 &&
        warden.GetEnemy()->hp() == 25, "armor break vulnerable");
  Check(play_id(warden, 1) && warden.GetEnemy()->hp() == 16, "vulnerable bonus damage");
  Check(client.ApplySnapshot(warden.Serialize()) &&
        client.GetEnemy()->vulnerable() == 2, "vulnerable snapshot");

  // 聚气让本回合能量从 3 变为 4，刚好够紧弦、卸甲锤和破阵连锤。
  Battle combo;
  combo.Setup({{CharacterId::kWarrior, "守钟人", 50, 50, {18, 6, 16, 20, 18}, {}}}, "mirror", 41);
  combo.Start();
  const auto* hero = combo.GetPlayer(0);
  Check(play_id(combo, 18) && hero->energy() == 4 && hero->block() == 2, "energy gain and block");
  Check(client.ApplySnapshot(combo.Serialize()) && client.GetPlayer(0)->energy() == 4,
        "extra energy snapshot");
  Check(play_id(combo, 6) && play_id(combo, 16) && hero->energy() == 2, "set up triple hit");
  const int hp = combo.GetEnemy()->hp();
  // 每击先加 2 力量，再算易伤，三击共 9 × 3 点。
  Check(play_id(combo, 20) && hero->energy() == 0 && hp - combo.GetEnemy()->hp() == 27,
        "strength and vulnerable on each hit");
  Check(play_id(combo, 18) && hero->energy() == 1, "zero cost at zero energy");

  Battle patrol;
  patrol.Setup({{CharacterId::kWarrior, "守钟人", 50, 50, {19, 19, 19, 19, 19, 19}, {}}}, "slime", 41);
  patrol.Start();
  const auto* guard = patrol.GetPlayer(0);
  Check(play_id(patrol, 19) && guard->energy() == 2 && guard->block() == 4 &&
        guard->hand().size() == 5 && guard->DrawPileCount() == 0, "patrol block and draw");

  Battle herbalist;
  herbalist.Setup({{CharacterId::kPoisoner, "雾药师", 50, 50, {17, 14}, {}}}, "slime", 41);
  herbalist.Start();
  Check(play_id(herbalist, 17) && herbalist.GetPlayer(0)->energy() == 3 &&
        herbalist.GetEnemy()->poison() == 1 && herbalist.GetEnemy()->hp() == 26, "poison needle energy");
  Check(play_id(herbalist, 14) && herbalist.GetPlayer(0)->energy() == 1 &&
        herbalist.GetEnemy()->poison() == 0 && herbalist.GetEnemy()->hp() == 16, "fierce catalyze");

  // 镜子看到技能牌会架 6 盾。催化先打 5 点，追伤的 3 点仍须扣掉最后 1 盾。
  Battle mirror;
  mirror.Setup({{CharacterId::kPoisoner, "雾药师", 50, 50, {8, 9, 10}, {}}}, "mirror", 41);
  mirror.Start();
  Check(play_id(mirror, 8) && mirror.EndTurn(0, &error) && mirror.GetEnemy()->block() == 6, "mirror shield");
  const int mirror_hp = mirror.GetEnemy()->hp();
  Check(play_id(mirror, 9) && mirror.GetEnemy()->poison() == 3, "poison through shield");
  Check(play_id(mirror, 10) && mirror.GetEnemy()->poison() == 0, "catalyst consumes all poison");
  Check(mirror.GetEnemy()->block() == 0 && mirror.GetEnemy()->hp() == mirror_hp - 2,
        "catalyst bonus respects block");
}

void CheckShields() {
  using namespace core;

  // 故意把撑钟架排在腕绳之前。撞钟步的 3 盾加上腕绳的 2 盾刚好触发加力。
  Battle relics;
  relics.Setup({{CharacterId::kWarrior, "守钟人", 40, 50, {3},
                 {"brace", "wrist_wrap", "dew_cup"}}}, "slime", 41);
  relics.Start();
  const auto* owner = relics.GetPlayer(0);
  Check(relics.PlayCard(0, 0, nullptr) && owner->block() == 3, "three block before turn ends");
  Check(relics.EndTurn(0, nullptr) && owner->strength() == 1, "wrist wrap before brace");
  Check(owner->hp() == 40, "dew cup heals one and slime hits for one");

  // 压梁式令镜子防御，11 盾全数保留。下一回合不再出牌，挡下攻击后余盾应清零。
  Battle retain;
  retain.Setup({{CharacterId::kWarrior, "守钟人", 50, 50, {5}, {}}}, "mirror", 41);
  retain.Start();
  const auto* keeper = retain.GetPlayer(0);
  Check(retain.PlayCard(0, 0, nullptr) && keeper->block() == 11, "gain eleven block");
  Check(retain.EndTurn(0, nullptr) && keeper->block() == 11, "retain all remaining block");
  Check(retain.EndTurn(0, nullptr) && keeper->block() == 0 && keeper->hp() == 50,
        "retain block only once");
}

// 对照主机的真实快照，确认客户端看到同一手牌、毒层、回合和生命。
void CheckBattle() {
  using namespace core;
  Battle host, client;
  host.Setup({{CharacterId::kWarrior, "守钟人", 50, 50, {1,1,1,1,1,1}, {"herb_pouch"}},
              {CharacterId::kPoisoner, "雾药师", 50, 50, {9,9,9,9,9}, {"dropper"}}}, "slime", 71);
  host.Start();
  Check(host.GetPlayer(0)->hand().size() == 6, "herb pouch");
  // 独立战斗分支和集成版的双人生命倍率不同，按开战生命检查毒伤。
  const int opening_hp = host.GetEnemy()->hp();
  Check(opening_hp > 4 && opening_hp == host.GetEnemy()->max_hp(), "enemy starts at full health");
  std::string error;
  Check(host.PlayCard(1, 0, &error) && host.GetEnemy()->poison() == 4, "dropper");
  Check(host.EndTurn(1, &error) && host.turn() == 1, "wait for ally");
  Check(!host.EndTurn(1, &error) && host.turn() == 1, "reject duplicate end turn");
  Check(host.GetEnemy()->hp() == opening_hp && host.GetEnemy()->poison() == 4, "no early poison tick");
  Check(host.EndTurn(0, &error) && host.turn() == 2, "advance after both players end turn");
  Check(host.GetEnemy()->hp() == opening_hp - 4, "poison deals four damage");
  Check(host.GetEnemy()->poison() == 3, "poison decays once");
  const auto state = host.Serialize();
  Check(client.ApplySnapshot(state) && client.Serialize() == state, "snapshot round trip");
  Check(!client.ApplySnapshot("P|") && client.Serialize() == state, "invalid snapshot");
}

bool LeaveRoom(core::Run& run, core::NodeType type) {
  const auto ticket = run.room_ticket();
  if (type == core::room::kShop) return run.LeaveShop(ticket);
  if (type == core::room::kEvent) return run.CompleteEvent(ticket);
  if (type == core::room::kRest) return run.ConfirmRest(ticket);
  return false;
}

void CheckBattleRewards(core::Run& run, bool guest_picks) {
  using namespace core;
  const auto before = run.players();
  const auto cards = run.EnsureReward();
  const auto loot = run.RollLoot();
  if (cards.size() != 2 || loot.size() != 2) {
    Check(false, "reward seats");
    return;
  }
  if (cards[0].size() != 3 || cards[1].size() != 3) {
    Check(false, "three choices per seat");
    return;
  }
  Check(cards == run.EnsureReward(), "reward order");
  for (int seat = 0; seat < 2; ++seat) {
    const auto pool = RewardCardIds(before[seat].id);
    const auto& offers = cards[seat];
    const std::set<int> unique(offers.begin(), offers.end());
    Check(unique.size() == 3, "distinct reward cards");
    for (int id : offers) Check(std::count(pool.begin(), pool.end(), id) == 1, "card owner");

    const auto payout = PreviewPayout(before[seat], run.current_node_type());
    const auto& player = run.players()[seat];
    Check(player.coins == before[seat].coins + payout.coins, "battle coins");
    if (run.quick_mode()) {
      Check(player.coins == kStartingCoins + (run.floor() + 1) * kBattleCoins, "quick coins");
    }
    const auto& relic = loot[seat].relic;
    if (payout.relic_ids.empty()) {
      Check(relic.empty() && player.relics == before[seat].relics, "no new relic");
    } else {
      Check(std::count(payout.relic_ids.begin(), payout.relic_ids.end(), relic) == 1 &&
            std::count(player.relics.begin(), player.relics.end(), relic) == 1, "elite relic");
    }
  }
  // RollLoot 已经入账。选牌或跳过都不应改变界面上显示的余额。
  const int coins[] = {run.players()[0].coins, run.players()[1].coins};
  const int floor = run.floor();
  const int guest_index = guest_picks ? 2 : -1;
  auto host_deck = before[0].deck;
  auto guest_deck = before[1].deck;
  host_deck.push_back(cards[0][0]);
  if (guest_picks) guest_deck.push_back(cards[1][2]);
  run.TakeReward(0, guest_index);
  Check(run.players()[0].deck == host_deck, "host takes first card");
  Check(run.players()[1].deck == guest_deck, "guest takes third card or skips");
  run.TakeReward(0, guest_index);
  Check(run.players()[0].deck == host_deck && run.players()[1].deck == guest_deck,
        "duplicate confirmation must not change decks");
  for (int seat = 0; seat < 2; ++seat) {
    if (run.players()[seat].coins == coins[seat]) continue;
    if (++coin_errors <= 4) {
      std::printf("FAIL TakeReward coins: seed %u, floor %d, seat %d, %d -> %d\n",
                  run.last_seed(), floor + 1, seat, coins[seat], run.players()[seat].coins);
    }
  }
}

// 种子 1 每层选下标 0。十五层版第三层进商店不消费，八层版连续战斗作对照。
void CheckClientCoins() {
  using namespace core;
  auto& run = Run::Get();
  run.NewCoopGame(CharacterId::kWarrior, 1);
  run.SetCharacter(1, CharacterId::kPoisoner);
  const bool quick = run.quick_mode();
  for (int floor = 0; floor < 4; ++floor) {
    const bool shop = !quick && floor == 2;
    run.ChooseNode(0);
    if (run.floor() != floor || run.chosen_node() != 0 || run.players().size() != 2 ||
        run.current_node_type() != (shop ? room::kShop : NodeType::kBattle)) {
      std::printf("FAIL client coins: check seed 1 route at floor %d\n", floor + 1);
      ++failures;
      return;
    }
    if (floor == 3) break;
    if (shop) {
      Check(run.LeaveShop(run.room_ticket()), "leave shop without buying");
    } else {
      run.EnsureReward();
      run.TakeReward(-1, -1);
    }
  }

  // 保存房主发出的三条真实消息。双方都跳过选牌，铜钱应只入账一次。
  const auto before_map = run.SerializeMap();
  const int before = run.players()[1].coins;
  run.EnsureReward();
  const int earned = run.players()[1].coins;
  const auto reward = run.SerializeReward();
  run.TakeReward(-1, -1);
  const auto next_map = run.SerializeMap();
  Check(before == kStartingCoins + (quick ? 3 : 2) * kBattleCoins, "guest starting balance");
  Check(earned == before + kBattleCoins, "host payout for guest");
  Check(run.floor() == 4 && run.players()[1].coins == earned, "host balance after skip");

  // Run 是共享实例。清空房主状态后，按客机收到的顺序回放，包含同一条奖励重发。
  run.Reset();
  if (!run.ApplyMap(before_map) || run.players().size() != 2) {
    Check(false, "client map before reward");
    return;
  }
  const int start = run.players()[1].coins;
  Check(run.ApplyReward(reward), "client receives reward");
  const int first = run.players()[1].coins;
  Check(run.ApplyReward(reward), "client receives repeated reward");
  const int repeat = run.players()[1].coins;
  if (!run.ApplyMap(next_map) || run.players().size() != 2) {
    Check(false, "client map after reward");
    return;
  }
  const int next = run.players()[1].coins;
  std::printf("Seed 1, floor 4, guest coins (before / reward / resend / next map)\n"
              "  Expected: %d / %d / %d / %d\n  Actual:   %d / %d / %d / %d\n",
              before, earned, earned, earned, start, first, repeat, next);
  Check(start == before, "client coins before reward");
  Check(first == earned, "client reward coins differ from host");
  Check(repeat == first, "resend changed client coins");
  Check(next == earned && run.floor() == 4, "client balance on next map");
}

void CheckRun() {
  using namespace core;
  auto& run = Run::Get();
  std::set<NodeType> visited;
  for (unsigned seed = 1; seed <= 100; ++seed) {
    // 房主可以选任一角色，卡牌与遗物归属应当跟随角色。
    CharacterId roles[] = {CharacterId::kWarrior, CharacterId::kPoisoner};
    if (seed % 2 == 0) std::swap(roles[0], roles[1]);
    run.NewCoopGame(roles[0], seed);
    run.SetCharacter(1, roles[1]);
    const bool quick = run.quick_mode();
    const int levels = quick ? tower::quick_levels : 15;
    if (run.floor_count() != levels || run.players().size() != 2) {
      Check(false, "cooperative setup");
      return;
    }
    Check(run.players()[0].id == roles[0] && run.players()[1].id == roles[1], "seat roles");
    const bool guest_picks = seed <= 50;  // 前 50 局双方选牌，后 50 局客机跳过。
    int battles = 0;
    for (int floor = 0; floor < levels; ++floor) {
      // 随机地图的下一层只开放与当前位置连通的节点。
      const int count = static_cast<int>(run.map()[floor].size());
      int index = 0;
      while (index < count && !run.CanEnterNode(index)) ++index;
      if (index < count) run.ChooseNode(index);
      if (run.chosen_node() != index) {
        Check(false, "reachable node");
        return;
      }
      const auto type = run.current_node_type();
      visited.insert(type);
      if (floor == levels - 1) break;
      if (type == NodeType::kBattle || type == room::kElite) {
        CheckBattleRewards(run, guest_picks);
        ++battles;
      } else {
        Check(!quick && run.EnsureReward().empty() && run.RollLoot().empty(), "no room rewards");
        Check(LeaveRoom(run, type), "leave noncombat room");
      }
      if (run.floor() != floor + 1) {
        Check(false, "advance exactly one floor");
        return;
      }
    }
    const auto seats = run.MakeSetups();
    const std::size_t host_size = 10 + battles;
    const std::size_t guest_size = guest_picks ? host_size : 10;
    Check(run.boss_floor() && run.current_node_type() == NodeType::kBoss && seats.size() == 2 &&
          seats[0].deck.size() == host_size && seats[1].deck.size() == guest_size, "boss decks");
    const auto& boss = run.CurrentEnemy().enemy_id;
    Check(quick ? boss == "quick_mirror" || boss == "quick_bell_lord"
                : boss == "mirror" || boss == "bell_lord", "cooperative boss");
    Check(run.EnsureReward().empty() && run.RollLoot().empty(), "no boss card or loot");
    run.SetHp(0, 1);
    Check(!run.chapter_finished(), "wait for second seat");
    run.SetHp(1, 1);
    Check(run.chapter_finished(), "boss settlement");
  }
  if (!run.quick_mode()) {
    Check(visited.count(room::kElite) && visited.count(room::kEvent) &&
          visited.count(room::kShop) && visited.count(room::kRest), "15-floor room coverage");
  }
  std::printf("Co-op: %d floors, %zu node types, 100 seeds\n", run.floor_count(), visited.size());
  run.NewGame(CharacterId::kWarrior, 7);
  Check(run.floor_count() == 15 && !run.quick_mode(), "seeded 15-floor solo");
  run.Reset();
}

// 精英战和商店共用未持有的遗物池。两名角色合起来应能拿到全部遗物。
void CheckRelics() {
  using namespace core;
  for (const auto& role : Characters()) {
    RunPlayer player;
    player.id = role.id;
    const auto payout = PreviewPayout(player, room::kElite);
    Check(payout.coins == kEliteCoins, "elite coins");
    for (const auto& relic : Relics()) {
      const bool allowed = relic.owner == kRelicUniversal || relic.owner == static_cast<int>(role.id);
      Check(std::count(payout.relic_ids.begin(), payout.relic_ids.end(), relic.id) == (allowed ? 1 : 0),
            "elite relic pool");
    }

    // 钱够买两次也不能重复购买，已持有的遗物不再出现在精英奖励中。
    auto shop = ShopStock::Open(player, 42, 6);
    const int index = static_cast<int>(shop.items.size()) - 1;
    player.coins = 160;
    Check(shop.Buy(player, index) && !shop.Buy(player, index) && player.coins == 80, "shop relic purchase");
    const auto remaining = PreviewPayout(player, room::kElite);
    Check(player.relics.size() == 1 && remaining.relic_ids.size() + 1 == payout.relic_ids.size() &&
          std::count(remaining.relic_ids.begin(), remaining.relic_ids.end(), player.relics.front()) == 0,
          "owned relic excluded");
    player.relics = payout.relic_ids;
    const auto full = PreviewPayout(player, room::kElite);
    Check(full.relic_ids.empty() && full.coins == kEliteCoins + kRelicReplacementCoins,
          "all relics owned");
  }
}

// 核对跨模块敌人表、卡牌、遗物与美术字体资源一一对应。
void CheckAssetsAndEnemies() {
  using namespace core;
  auto* files = cocos2d::FileUtils::getInstance();
  for (const auto& role : Characters()) {
    for (int id : CharacterCardIds(role.id)) {
      Check(files->isFileExist(CardArtPath(id)), "missing card art");
    }
  }
  for (const auto& relic : Relics()) {
    Check(!relic.desc.empty() && !FindShopCard(relic.name), "relic description");
    Check(files->isFileExist("ui/relics/" + relic.id + ".jpg"), "missing relic art");
  }
  for (int floor = 0; floor < tower::quick_levels; ++floor) {
    const auto pool = EnemyIdsForFloor(floor);
    Check(!pool.empty(), "empty floor enemy pool");
    for (const auto& id : pool) {
      const auto& enemy = GetEnemy(id);
      Check(enemy.id == id && !enemy.name.empty() && enemy.hp > 0 && !enemy.pattern.empty(),
            "floor enemy definition");
    }
  }
  for (const char* id : {"slime", "thief", "lantern", "watchman", "rust_doll", "silent_actor",
                         "chain_beast", "bronze_guard", "bell_envoy", "jailer", "mirror", "bell_lord"}) {
    const auto& enemy = GetEnemy(id);
    Check(enemy.id == id && !enemy.name.empty() && enemy.hp > 0 && !enemy.pattern.empty(), "enemy definition");
    Check(files->isFileExist("ui/" + enemy.id + ".jpg"), "missing enemy portrait");
  }
  for (const char* ui_asset : {"ui/warden.jpg", "ui/herbalist.jpg", "ui/belfry.jpg",
                               "ui/belfry-frost.jpg", "ui/crest.jpg", "ui/bell.jpg",
                               "ui/round.png", "ui/edge.png", "ui/glint.png",
                               "ui/fonts/SourceHanSansCN-Medium.otf",
                               "ui/fonts/SourceHanSerifCN-Bold.otf"}) {
    Check(files->isFileExist(ui_asset), "missing core ui asset");
  }
}
}  // 匿名命名空间

int main(int argc, char* argv[]) {
  if (argc == 2 && std::string(argv[1]) == "--client-coins") {
    CheckClientCoins();
    if (failures) return 1;
    std::puts("PASS client reward coins");
    return 0;
  }
  if (argc != 1) {
    std::puts("Usage: ContentCheck.exe [--client-coins]");
    return 2;
  }
  for (const auto& role : core::Characters()) CheckCards(role);
  Check(core::Relics().size() == 8, "relic catalog");
  CheckRelics();
  CheckAssetsAndEnemies();
  CheckCardMechanics();
  CheckShields();
  CheckBattle();
  CheckRun();
  if (coin_errors) std::printf("FAIL TakeReward balance changes: %d seat results\n", coin_errors);
  if (failures || coin_errors) {
    std::printf("Other failed checks: %d\n", failures);
    return 1;
  }
  std::puts("PASS 20 cards, 8 relics, 12 enemies, battle snapshots and 100 chapter seeds");
  return 0;
}
