#include "Content.h"

namespace core {
namespace {

CardDef TestCard(int id, int cost, int damage, int hits = 1, int block = 0,
                 int poison = 0, int draw = 0, bool consume_poison = false) {
  CardDef card;
  card.id = id;
  card.cost = cost;
  card.damage = damage;
  card.hits = hits;
  card.block = block;
  card.poison = poison;
  card.draw = draw;
  card.consume_poison = consume_poison;
  card.type = damage > 0 ? CardType::kAttack : CardType::kSkill;
  return card;
}

CardDef InvalidCard() {
  CardDef card = TestCard(4, 1, 2);
  card.strength = -1;
  return card;
}

}  // namespace

const CardDef& GetCard(int id) {
  static const std::vector<CardDef> cards = {
      TestCard(1, 1, 6), TestCard(2, 1, 0, 1, 5), TestCard(3, 1, 5, 2),
      InvalidCard(), TestCard(5, 4, 12), TestCard(6, 1, 2, 1, 3),
      TestCard(7, 1, 0, 1, 0, 0, 2), TestCard(8, 1, 0, 1, 0, 0, -1),
      TestCard(9, 1, 2, 1, 0, 0, 1),
      TestCard(10, 1, 0, 1, 0, 3), TestCard(11, 1, 4, 1, 0, 2),
      TestCard(12, 1, 5, 1, 0, 0, 0, true), TestCard(13, 1, 0, 1, 0, 2, 0, true),
      TestCard(14, 1, 0, 1, 0, -1), TestCard(15, 1, 0, 1, 0, 40),
      {16, "蓄力", CardType::kSkill, 1, 0, 1, 0, 0, 0, 2, 2, 2},
      {17, "留盾", CardType::kSkill, 1, 0, 1, 11, 0, 0, 0, 0, 0, false, true},
      TestCard(18, 1, 100)};
  for (const CardDef& card : cards) {
    if (id == card.id) {
      return card;
    }
  }
  static const CardDef missing = TestCard(-1, 0, 0);
  return missing;
}

}  // namespace core
