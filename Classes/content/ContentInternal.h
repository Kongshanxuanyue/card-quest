#pragma once

#include <string>
#include <vector>

#include "Types.h"

namespace core {
struct CardDef;
struct RelicDef;

// 图鉴展示完整设计，冒险通过 RewardCardIds 和 Relics 取得可发放的内容。
std::vector<int> CharacterCardIds(CharacterId role);
bool IsPlayableCard(int id);
const std::vector<RelicDef>& AllRelics();
bool IsDropRelic(const RelicDef& relic);
std::string CardArtPath(int id);
std::string CardEffectText(const CardDef& card);
std::string CardSourceText(int id);
std::string RewardDirectionText(int id);
}  // core 命名空间
