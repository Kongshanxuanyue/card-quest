#pragma once

#include <string>
#include <vector>

#include "Types.h"

namespace core {
struct CardDef;

// 图鉴与战斗共用同一份卡表，冒险通过起始牌组、RewardCardIds 和 Relics 发放内容。
std::vector<int> CharacterCardIds(CharacterId role);
bool IsPlayableCard(int id);
const CardDef* FindShopCard(const std::string& title);
std::string CardArtPath(int id);
std::string CardEffectText(const CardDef& card);
std::string CardSourceText(int id);
std::string RewardDirectionText(int id);
}  // core 命名空间
