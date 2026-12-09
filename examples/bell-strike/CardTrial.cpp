#include "CardTrial.h"

#include <algorithm>
#include "content/ContentInternal.h"

constexpr int CardTrial::kPlayerHp;
constexpr int CardTrial::kTargetHp;

core::PlayerSetup RelicDemoPlayer() {
  const auto& role = core::GetCharacter(core::CharacterId::kPoisoner);
  return {role.id, role.name, role.max_hp, role.max_hp, role.deck,
          {"herb_pouch", "dropper", "wrist_wrap"}};
}

TrialSession::TrialSession() {
  For(core::CharacterId::kWarrior).Reset(core::CharacterId::kWarrior);
  For(core::CharacterId::kPoisoner).Reset(core::CharacterId::kPoisoner);
}

CardTrial& TrialSession::For(core::CharacterId role) {
  return trials_[role == core::CharacterId::kPoisoner ? 1 : 0];
}

// 自由练习把该角色的每种牌各发一张，方便立即试招。另把角色的起始牌组洗入抽牌堆，供后续回合使用。
void CardTrial::Reset(core::CharacterId role) {
  *this = CardTrial{};
  rng_.seed(1789);  // 固定种子，方便用相同的抽牌顺序反复练习同一套连招。
  hand = core::CharacterCardIds(role);
  draw_pile = core::GetCharacter(role).deck;
  std::shuffle(draw_pile.begin(), draw_pile.end(), rng_);
  message = role == core::CharacterId::kWarrior
                ? "点击下方「钟锤击」试一次：消耗 1 能量，铜钟失去 6 点耐久。"
                : "点击「滴毒」施加 3 层中毒。结束回合时结算毒伤，也可以用「催化」立即引爆。";
}

// 选牌页的情报与实际战斗读取同一份行动序列，零表示蓄势。
std::array<int, 3> CardTrial::EncounterPattern(bool final_bell) {
  return final_bell ? std::array<int, 3>{{8, 0, 14}} : std::array<int, 3>{{5, 0, 9}};
}

// 这两座铜钟供 D 模块的构筑试炼使用，正式敌人的行动由战斗模块处理。
void CardTrial::BeginEncounter(const core::PlayerSetup& player, bool final_bell, unsigned seed) {
  *this = CardTrial{};
  // 上一战的临时状态已经清空。这里带入本局剩余生命，并用传入的整副牌重新建立抽牌堆。
  player_hp = player.hp;
  player_max = player.max_hp;
  relics = player.relics;
  target_max = target_hp = final_bell ? 42 : 24;
  strikes_ = EncounterPattern(final_bell);
  rng_.seed(seed);
  draw_pile = player.deck;
  std::shuffle(draw_pile.begin(), draw_pile.end(), rng_);
  // 先发基础起手，再按装备顺序结算开场遗物。记录实际抽到的张数，牌堆不足时也能对上。
  message = "起手抽到 " + std::to_string(Draw(5)) + " 张。";
  Record(message);
  TriggerRelics(core::RelicTrigger::kBattleStart);
}

void CardTrial::Record(const std::string& event) {
  if (!relics.empty()) history.push_back("第 " + std::to_string(turn) + " 回合  ·  " + event);
}

// 同一时机按装备先后触发。效果来自 D 的遗物表，只有成功出的施毒牌能触发滴管。
void CardTrial::TriggerRelics(core::RelicTrigger timing, const core::CardDef* played) {
  using E = core::RelicEffect;
  for (const auto& id : relics) {
    const auto& relic = core::GetRelic(id);
    if (relic.id.empty() || relic.trigger != timing) continue;
    std::string effect;
    switch (relic.effect) {
      case E::kDrawStart: {
        const int drawn = Draw(relic.value);
        effect = "加抽 " + std::to_string(drawn) + " 张，手牌 " + std::to_string(hand.size()) + " 张";
        break;
      }
      case E::kBlockStart:
      case E::kBlockTurnEnd:
        block += relic.value;
        effect = "护盾 +" + std::to_string(relic.value) + "，现有 " + std::to_string(block) + " 点";
        break;
      case E::kPoisonBonus:
        if (!played || played->poison <= 0) continue;
        poison += relic.value;
        effect = "中毒 +" + std::to_string(relic.value) + "，共 " + std::to_string(poison) + " 层";
        break;
      default:
        continue;
    }
    const auto event = relic.name + "：" + effect + "。";
    Record(event);
    message += event;
  }
}

// 预估现在结束回合会掉多少生命。毒伤足以击破铜钟时没有回击，否则用本轮攻击值减去已有护盾。
int CardTrial::ProjectedLoss() const {
  if (Finished() || poison >= target_hp) return 0;
  int projected_block = block;
  for (const auto& id : relics) {
    const auto& relic = core::GetRelic(id);
    if (relic.trigger == core::RelicTrigger::kTurnEnd && relic.effect == core::RelicEffect::kBlockTurnEnd)
      projected_block += relic.value;
  }
  return std::min(player_hp, std::max(0, Incoming() - projected_block));
}

// 从抽牌堆末尾取牌。堆空时洗回弃牌，两堆都空就停止，返回实际拿到的张数。
int CardTrial::Draw(int count) {
  int drawn = 0;
  while (drawn < count) {
    if (draw_pile.empty()) {
      if (discard.empty()) break;
      draw_pile.swap(discard);
      std::shuffle(draw_pile.begin(), draw_pile.end(), rng_);
    }
    hand.push_back(draw_pile.back());
    draw_pile.pop_back();
    ++drawn;
  }
  return drawn;
}

// 战场和牌册共用出牌条件。催化的基础伤害始终有效，毒层只影响追加伤害。
std::string CardTrial::Unavailable(int id) const {
  if (Finished()) return "本次演练已结束";
  if (std::find(hand.begin(), hand.end(), id) == hand.end()) return "这张牌不在手中";
  const auto& card = core::GetCard(id);
  if (card.id < 0) return "缺少卡牌定义";
  if (energy < card.cost) return "能量不足";
  return {};
}

bool CardTrial::Play(int id, int slot) {
  const auto reason = Unavailable(id);
  if (!reason.empty()) {
    message = reason;
    return false;
  }
  const auto& card = core::GetCard(id);
  // 战场传入手牌位置，先核对这一格的牌号再扣费。牌册只传牌号，就取手中第一张同名牌。
  if (slot >= 0 && (static_cast<size_t>(slot) >= hand.size() || hand[slot] != id)) return false;
  hand.erase(slot < 0 ? std::find(hand.begin(), hand.end(), id) : hand.begin() + slot);
  energy -= card.cost;
  // 以出牌前的毒层判断续毒和消耗量，避免本牌刚施加的毒触发自己的额外抽牌。
  const auto& rules = core::GetTrialCardRules(id);
  const int old_poison = poison;
  const int spent = card.consume_poison ? old_poison : std::min(old_poison, rules.max_poison_for_block);
  const int gained_block = card.block + spent * rules.block_per_poison;
  // 力量和已有易伤逐击计算，易伤的半点向下取整。催化在攻击后追加毒层伤害。
  int per_hit = card.damage > 0 ? card.damage + strength : 0;
  if (vulnerable > 0) per_hit += per_hit / 2;
  const int damage = std::min(target_hp, per_hit * card.hits + (card.consume_poison ? spent * rules.damage_per_poison : 0));
  target_hp -= damage;
  poison += card.poison - spent;
  vulnerable += card.vulnerable;
  energy += card.energy;  // 先支付卡面费用，再返还能量，本回合可以超过起始的 3 点。
  block += gained_block;
  strength += card.strength;
  retain = retain || card.retain_block;
  const int requested = card.draw + (old_poison > 0 ? rules.draw_if_poisoned : 0);
  const int drawn = Draw(requested);
  discard.push_back(id);  // 先结算抽牌再弃掉当前牌，防止洗牌时立刻抽回它。
  message = card.name + "已打出。";
  if (damage > 0) message += "铜钟失去 " + std::to_string(damage) + " 点耐久。";
  if (spent) message += "消耗 " + std::to_string(spent) + " 层毒。";
  if (gained_block) message += "获得 " + std::to_string(gained_block) + " 点护盾。";
  if (card.poison) message += "中毒 +" + std::to_string(card.poison) + "。";
  if (card.vulnerable) message += "易伤 +" + std::to_string(card.vulnerable) + "。";
  if (card.energy) message += "能量 +" + std::to_string(card.energy) + "。";
  if (card.strength) message += "力量 +" + std::to_string(card.strength) + "。";
  if (requested) message += "抽到 " + std::to_string(drawn) + " 张牌。";
  if (target_hp == 0) message += "铜钟已击破。";
  Record(message);
  if (!Finished()) TriggerRelics(core::RelicTrigger::kCardPlayed, &card);
  return true;
}

void CardTrial::EndTurn() {
  if (Finished()) return;
  // 先弃牌并结算玩家的回合结束遗物，再结算敌人的中毒和回击。腕绳的护盾能挡住本次回击。
  discard.insert(discard.end(), hand.begin(), hand.end());
  hand.clear();
  message.clear();
  TriggerRelics(core::RelicTrigger::kTurnEnd);
  const int tick = std::min(target_hp, poison);
  target_hp -= tick;
  if (poison > 0) --poison;
  if (tick) {
    const auto event = "中毒造成 " + std::to_string(tick) + " 点伤害，余 " + std::to_string(poison) + " 层。";
    Record(event);
    message += event;
  }
  if (!target_hp) {
    message += "铜钟已击破。";
    Record("铜钟已击破。");
    return;
  }
  // 铜钟按预告行动，先消耗护盾，再从玩家生命中扣除余下的伤害。
  const int incoming = Incoming();
  const int absorbed = std::min(block, incoming);
  block -= absorbed;
  const int lost = std::min(player_hp, incoming - absorbed);
  player_hp -= lost;
  const auto reply = incoming ? "回击 " + std::to_string(incoming) + "，护盾抵消 " +
                                    std::to_string(absorbed) + "，损失 " + std::to_string(lost) + " 生命。"
                              : "铜钟蓄势，这回合没有攻击。";
  Record(reply);
  message += reply;
  if (!player_hp) {
    message += "演练结束。";
    return;
  }
  // 双方都存活才开启下回合。留盾只生效一次，随后恢复 3 能量并尝试抽 5 张牌。
  if (!retain) block = 0;
  if (vulnerable > 0) --vulnerable;  // 铜钟行动后减一层，毒伤单独结算。
  retain = false;
  ++turn;
  energy = 3;
  const int drawn = Draw(5);
  message += "新回合抽 " + std::to_string(drawn) + " 张牌。";
}
