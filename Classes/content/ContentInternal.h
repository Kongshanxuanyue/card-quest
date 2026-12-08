#pragma once

// ============================================================================
// 主责：D（内容与界面）
// 范围：D 内部头文件，不参与跨模块契约。只有 D 的卡牌界面使用。
// ============================================================================

#include <string>
#include <vector>
#include "Types.h"

namespace core {

struct CardDef;
// 牌册按角色列出所有可用牌种，每种只列一次。选人时显示的初始牌组则按实际份数统计。
std::vector<int> CharacterCardIds(CharacterId id);
std::string CardEffectText(const CardDef& card);

// 卡面文字：名称、费用和描述。描述文本由 D 自己维护，不放进 CardDef。
std::string CardText(int id);

}  // core 命名空间
