#pragma once

#include <string>
#include <vector>

#include "Types.h"

namespace core {
struct CardDef;

// 商店、事件、图鉴和战斗都用卡表里的效果生成说明。
std::vector<int> CharacterCardIds(CharacterId role);
bool IsPlayableCard(int id);
const CardDef* FindShopCard(const std::string& title);
std::string CardArtPath(int id);
std::string CardEffectText(const CardDef& card);
std::string CardSourceText(int id);
std::string RewardDirectionText(int id);
}  // core 命名空间
