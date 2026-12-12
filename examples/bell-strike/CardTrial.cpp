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
  draw_pile = core::TrialCharacter(role).deck;
  std::shuffle(draw_pile.begin(), draw_pile.end(), rng_);
  message = role == core::CharacterId::kWarrior
                ? "先打「架盾」，再翻页看「卸甲锤」能打多少伤害。留着护盾能抵挡回击。"
                : "先打「滴毒」，再翻页用「萃毒针」换回能量。留着毒层能在回合结束时造成伤害。";
}

// 试玩、奖励预告和 A 的基础战斗共用铜钟数据。零攻回合显示为蓄势。
const core::EnemyDef& TrialBell(bool final_bell) {
  using core::IntentType;
  static const core::EnemyDef first{"practice_first_bell", "初鸣", 24,
      {{IntentType::kAttack, 5}, {IntentType::kAttack, 0}, {IntentType::kAttack, 9}}, ""};
  static const core::EnemyDef final{"practice_final_bell", "镇塔洪钟", 42,
      {{IntentType::kAttack, 8}, {IntentType::kAttack, 0}, {IntentType::kAttack, 14}}, ""};
  return final_bell ? final : first;
}

int CardTrial::AttackAt(int index) const {
  // 自由练习用固定的六点回击；构筑试炼依次读取敌人行动。
  return bell_ ? bell_->pattern[index % bell_->pattern.size()].value : 6;
}

// 界面从第 1 回合开始计数，敌人的行动表从下标 0 开始。
int CardTrial::Incoming() const { return AttackAt(turn - 1); }
int CardTrial::NextIncoming() const { return AttackAt(turn); }
bool CardTrial::Finished() const { return player_hp == 0 || target_hp == 0; }

// 这两座铜钟供 D 模块的构筑试炼使用，正式敌人的行动由战斗模块处理。
void CardTrial::BeginEncounter(const core::PlayerSetup& player, bool final_bell, unsigned seed) {
  *this = CardTrial{};
  // 上一战的临时状态已经清空。这里带入本局剩余生命，并用传入的整副牌重新建立抽牌堆。
  player_hp = player.hp;
  player_max = player.max_hp;
  relics = player.relics;
  bell_ = &TrialBell(final_bell);
  target_max = target_hp = bell_->hp;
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

CardAmounts CardTrial::Preview(const core::CardDef& card) const {
  const auto& rules = core::GetTrialCardRules(card.id);
  CardAmounts result;
  result.block_spent = std::min(block, rules.max_block_for_damage);
  result.poison_spent = card.consume_poison ? poison : std::min(poison, rules.max_poison_for_block);
  result.block_gained = card.block + result.poison_spent * rules.block_per_poison;
  // 力量与易伤作用于每次基础攻击。花盾和引爆的追加伤害只结算一次。
  int per_hit = card.damage > 0 ? card.damage + strength : 0;
  if (vulnerable > 0) per_hit += per_hit / 2;
  int bonus = result.block_spent * core::kDamagePerShieldSpent;
  if (card.consume_poison) bonus += result.poison_spent * rules.damage_per_poison;
  result.damage = std::min(target_hp, per_hit * card.hits + bonus);
  result.energy_gained = card.energy;
  // 萃毒针必须先付费。出牌前够两层才换能量，不会扣掉单独的一层。
  if (rules.poison_for_energy > 0 && poison >= rules.poison_for_energy) {
    result.poison_spent = rules.poison_for_energy;
    ++result.energy_gained;
  }
  result.draw = card.draw + (poison > 0 ? rules.draw_if_poisoned : 0);
  return result;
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
  // 和牌面预览一样，先用出牌前的状态计算效果，避免本牌刚施加的毒触发自己的额外抽牌。
  const auto effect = Preview(card);
  hand.erase(slot < 0 ? std::find(hand.begin(), hand.end(), id) : hand.begin() + slot);
  energy -= card.cost;
  target_hp -= effect.damage;
  poison += card.poison - effect.poison_spent;
  vulnerable += card.vulnerable;
  energy += effect.energy_gained;
  block += effect.block_gained - effect.block_spent;
  strength += card.strength;
  retain = retain || card.retain_block;
  const int drawn = Draw(effect.draw);
  discard.push_back(id);  // 先结算抽牌再弃掉当前牌，防止洗牌时立刻抽回它。
  message = card.name + "已打出。";
  if (effect.damage) message += "铜钟失去 " + std::to_string(effect.damage) + " 点耐久。";
  if (effect.poison_spent) message += "消耗 " + std::to_string(effect.poison_spent) + " 层毒。";
  if (effect.block_spent) message += "消耗 " + std::to_string(effect.block_spent) + " 点护盾。";
  if (effect.block_gained) message += "获得 " + std::to_string(effect.block_gained) + " 点护盾。";
  if (card.poison) message += "中毒 +" + std::to_string(card.poison) + "。";
  if (card.vulnerable) message += "易伤 +" + std::to_string(card.vulnerable) + "。";
  if (effect.energy_gained) message += "能量 +" + std::to_string(effect.energy_gained) + "。";
  if (card.strength) message += "力量 +" + std::to_string(card.strength) + "。";
  if (effect.draw) message += "抽到 " + std::to_string(drawn) + " 张牌。";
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
