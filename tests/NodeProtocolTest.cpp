// 独立控制台测试，不依赖 Cocos2d-x。
#include "world/NodeProtocol.h"

#include <iostream>

using namespace core;
using namespace core::node_protocol;

int main() {
  static_assert(static_cast<int>(NodeType::kBattle) == 0, "legacy battle");
  static_assert(static_cast<int>(NodeType::kBoss) == 1, "legacy boss");
  const MapNode legacy{NodeType::kBattle, "thief"};
  if (legacy.column != -1 || !legacy.next_ids.empty() ||
      !EnterMessage(42, 0, legacy).empty()) return 1;

  struct Example {
    int floor;
    MapNode node;
    Scene scene;
    const char* message;
  };
  const Example examples[] = {
      {0, {NodeType::kBattle, "thief", 1, 1, {4, 5}}, Scene::kBattle, "ENTER|42|0|1|battle"},
      {4, {room::kElite, "bronze_guard", 14, 2, {17}}, Scene::kBattle, "ENTER|42|4|14|elite"},
      {14, {NodeType::kBoss, "mirror", 42, 1, {}}, Scene::kBattle, "ENTER|42|14|42|boss"},
      {4, {room::kShop, "", 12, 0, {15}}, Scene::kShop, "ENTER|42|4|12|shop"},
      {1, {room::kEvent, "", 4, 1, {7}}, Scene::kEvent, "ENTER|42|1|4|event"},
      {5, {room::kRest, "", 15, 0, {18}}, Scene::kRest, "ENTER|42|5|15|rest"},
  };
  for (const auto& item : examples) {
    const auto* route = FindRoute(item.node.type);
    const auto msg = EnterMessage(42, item.floor, item.node);
    if (!route || route->scene != item.scene || msg != item.message) return 2;
    std::cout << msg << '\n';
  }
  MapNode invalid{room::kShop, "thief", 12, 0, {15}};
  if (!EnterMessage(42, 4, invalid).empty()) return 3;
  invalid.type = static_cast<NodeType>(99);
  if (!EnterMessage(42, 4, invalid).empty()) return 4;
  if (!EnterMessage(0, 0, examples[0].node).empty() ||
      !EnterMessage(42, -1, examples[0].node).empty()) return 5;
  std::cout << "PASS node protocol\n";
}
