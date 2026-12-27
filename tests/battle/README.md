# 战斗核心独立测试

在仓库根目录运行以下命令，需要 CMake 3.15 以上和支持 C++14 的编译器。

```sh
cmake -S tests/battle -B build/battle-tests -DCMAKE_BUILD_TYPE=Release
cmake --build build/battle-tests --config Release
cd build/battle-tests
ctest -C Release --output-on-failure
```

预期 18 项通过。单独复查中毒可在构建目录运行 `ctest -C Release -R battle.poison --output-on-failure`。失败时查看输出中的文件名、行号和判断条件。

Windows 下如果链接器报 LNK1201 且报错路径出现乱码，改用纯英文目录重新配置。只需保留仓库中的 `Classes/content` 和 `tests/battle` 两个目录及其相对位置即可运行这套测试。

| 测试 | 主要检查点 |
| --- | --- |
| setup、opening_draw、hand、start | 玩家初始化、固定种子复现、独立牌堆和重复开战 |
| reshuffle、card_draw | 牌堆耗尽、洗回弃牌、出牌触发抽牌 |
| relic_start、enemy_start | 开局遗物、敌人初始化、空意图 |
| basic_combat、poison、effects | 非法操作不扣资源、双人回合、毒伤、留盾、易伤、镜子与战后治疗 |
| snapshot、piles | 快照往返、畸形数据回滚、旧快照兼容、缺失或重复的牌堆摘要 |
| replay | 同一种子两场战斗跑 8 回合，只在一场反复查看牌堆，逐步比较快照与总牌数 |
| rejected_actions | 手牌越界、能量不足、重复结束和非法席位都要给出反馈，之后的抽牌仍与对照局一致 |
| turn_order | 分别让两名玩家先结束，检查遗物触发、毒伤只扣一次、护盾和客户端快照 |
| intent_display | 单人和双人的攻击文字、联机意图字段及两人的实际扣血 |
| combat_log | 同角色席位、护盾与实扣生命、毒杀和 1000 回合长日志同步 |

测试直接编译项目的 `Battle.cpp`、`BattleDeck.cpp`。三个 `*_test_catalog.cpp` 提供固定的卡牌、敌人和遗物数据，编号仅用于测试。运行时无需 Cocos2d-x、游戏素材或网络。双人测试覆盖战斗逻辑和状态同步，局域网连接另行实测。

## 答辩现场复查

在上面生成的构建目录运行 `ctest -C Release -V -R battle.turn_order`。先结束的席位依次为 0、1。两次结果都应显示毒层从 4 变成 3，敌人生命减少 4，甲剩余 50 生命并获得 1 点力量。

测试敌人基础生命为 30，攻击为 6。A 分支已同步队长的双人规则。生命按 1.9 倍取整，输出 57 → 53，乙没有护盾，生命降到 44。具体结算步骤见模块设计报告中的[双人回合时序](../../docs/A%20-%20战斗与卡牌.md#双人回合时序)。
