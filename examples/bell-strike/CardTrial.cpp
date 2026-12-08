#include "CardTrial.h"

#include <algorithm>
#include "content/ContentInternal.h"

constexpr int CardTrial::kPlayerHp;
constexpr int CardTrial::kTargetHp;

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

// 这两座铜钟供 D 模块的构筑试炼使用，正式敌人的行动由战斗模块处理。
void CardTrial::BeginEncounter(const std::vector<int>& deck, int hp, int max_hp, bool final_bell,
                               unsigned seed, const std::string& relic_id) {
  *this = CardTrial{};
  // 上一战的临时状态已经清空。这里带入本局剩余生命，并用传入的整副牌重新建立抽牌堆。
  player_hp = hp;
  player_max = max_hp;
  target_max = target_hp = final_bell ? 42 : 24;
  strikes_ = final_bell ? std::array<int, 3>{{8, 0, 14}} : std::array<int, 3>{{5, 0, 9}};
  rng_.seed(seed);
  draw_pile = deck;
  std::shuffle(draw_pile.begin(), draw_pile.end(), rng_);
  // 先确定开场遗物，再发起手。铜扣给护盾，百草囊则让本场第一手多一张。
  int opening = 5;
  const auto& relic = core::GetRelic(relic_id);
  if (!relic.id.empty()) {
    if (relic.effect == core::RelicEffect::kBlockStart) block = relic.value;
    if (relic.effect == core::RelicEffect::kDrawStart) opening += relic.value;
  }
  Draw(opening);
  message = "先看右侧意图，再决定出牌。每回合 3 能量，结束时弃掉剩余手牌。";
}

// 预估现在结束回合会掉多少生命。毒伤足以击破铜钟时没有回击，否则用本轮攻击值减去已有护盾。
int CardTrial::ProjectedLoss() const {
  if (Finished() || poison >= target_hp) return 0;
  return std::min(player_hp, std::max(0, Incoming() - block));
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

// 空字符串表示可以出牌。战场和牌册都先用它检查手牌、费用以及催化所需的毒层。
std::string CardTrial::Unavailable(int id) const {
  if (Finished()) return "本次演练已结束";
  if (std::find(hand.begin(), hand.end(), id) == hand.end()) return "这张牌不在手中";
  const auto& card = core::GetCard(id);
  if (card.id < 0) return "缺少卡牌定义";
  if (energy < card.cost) return "能量不足";
  if (card.consume_poison && !poison) return "先给铜钟施加中毒";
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
  // 力量加在每一击上，之后才乘连击次数。催化把现有毒层加到这次伤害中，例如基础伤害 5 加上 3 层毒得到 8。
  const int base = card.damage > 0 ? (card.damage + strength) * card.hits : 0;
  const int damage = std::min(target_hp, base + (card.consume_poison ? poison : 0));
  target_hp -= damage;
  if (card.consume_poison) poison = 0;
  poison += card.poison;
  block += card.block;
  strength += card.strength;
  retain = retain || card.retain_block;
  const int drawn = Draw(card.draw);
  discard.push_back(id);  // 先结算抽牌再弃掉当前牌，防止洗牌时立刻抽回它。
  message = card.name + "已打出。";
  if (damage > 0) message += "铜钟失去 " + std::to_string(damage) + " 点耐久。";
  if (card.block) message += "获得 " + std::to_string(card.block) + " 点护盾。";
  if (card.poison) message += "中毒 +" + std::to_string(card.poison) + "。";
  if (card.strength) message += "力量 +" + std::to_string(card.strength) + "。";
  if (card.draw) message += "抽到 " + std::to_string(drawn) + " 张牌。";
  if (target_hp == 0) message += "铜钟已击破。";
  return true;
}

void CardTrial::EndTurn() {
  if (Finished()) return;
  // 先弃掉剩余手牌，再按当前毒层扣铜钟耐久。铜钟被毒击破时直接结束战斗，玩家不会再受到回击。
  discard.insert(discard.end(), hand.begin(), hand.end());
  hand.clear();
  const int tick = std::min(target_hp, poison);
  target_hp -= tick;
  if (poison > 0) --poison;
  message = tick ? "中毒造成 " + std::to_string(tick) + " 点伤害。" : "";
  if (!target_hp) {
    message += "铜钟已击破。";
    return;
  }
  // 铜钟按预告行动，先消耗护盾，再从玩家生命中扣除余下的伤害。
  const int incoming = Incoming();
  const int absorbed = std::min(block, incoming);
  block -= absorbed;
  const int lost = std::min(player_hp, incoming - absorbed);
  player_hp -= lost;
  message += incoming ? "铜钟回击，护盾抵消 " + std::to_string(absorbed) + " 点，损失 " +
                            std::to_string(lost) + " 点生命。"
                      : "铜钟蓄势，这回合没有攻击。";
  if (!player_hp) {
    message += "演练结束。";
    return;
  }
  // 双方都存活才开启下回合。留盾只生效一次，随后恢复 3 能量并尝试抽 5 张牌。
  if (!retain) block = 0;
  retain = false;
  ++turn;
  energy = 3;
  const int drawn = Draw(5);
  message += "新回合抽 " + std::to_string(drawn) + " 张牌。";
}
