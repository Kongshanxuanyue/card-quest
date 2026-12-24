#pragma once

#include "Run.h"

namespace core {
namespace node_protocol {

// V2 只描述进入哪个房间。敌人和商品等内容由相应场景提供。
enum class Scene { kBattle, kShop, kEvent, kRest };

struct Route {
  NodeType type;
  const char* token;
  Scene scene;
};

inline const Route* FindRoute(NodeType type) {
  static const Route routes[] = {
      {NodeType::kBattle, "battle", Scene::kBattle},
      {room::kElite, "elite", Scene::kBattle},
      {NodeType::kBoss, "boss", Scene::kBattle},
      {room::kShop, "shop", Scene::kShop},
      {room::kEvent, "event", Scene::kEvent},
      {room::kRest, "rest", Scene::kRest},
  };
  for (const auto& route : routes) {
    if (route.type == type) return &route;
  }
  return nullptr;
}

// 调用方负责验证本局、当前层、可达性和阶段。此处仅编码节点入口。
inline std::string EnterMessage(unsigned run_id, int floor, const MapNode& node) {
  const auto* route = FindRoute(node.type);
  if (!route || run_id == 0 || floor < 0 || node.node_id < 0) return {};
  if (route->scene != Scene::kBattle && !node.enemy_id.empty()) return {};
  return "ENTER|" + std::to_string(run_id) + "|" + std::to_string(floor) +
         "|" + std::to_string(node.node_id) + "|" + route->token;
}

}  // namespace node_protocol
}  // namespace core
