# 战斗核心独立测试

在仓库根目录运行以下命令，需要 CMake 3.15 以上和支持 C++14 的编译器。

```sh
cmake -S tests/battle -B build/battle-tests -DCMAKE_BUILD_TYPE=Release
cmake --build build/battle-tests --config Release
cd build/battle-tests
ctest -C Release --output-on-failure
```

预期 13 项通过。单独复查中毒可在构建目录运行 `ctest -C Release -R battle.poison --output-on-failure`。失败时查看输出中的文件名、行号和判断条件。

| 测试 | 主要检查点 |
| --- | --- |
| setup、opening_draw、hand、start | 玩家初始化、固定种子复现、独立牌堆和重复开战 |
| reshuffle、card_draw | 牌堆耗尽、洗回弃牌、出牌触发抽牌 |
| relic_start、enemy_start | 开局遗物、敌人初始化、空意图 |
| basic_combat、poison、effects | 非法操作不扣资源、双人回合、毒伤、留盾、易伤、镜子与战后治疗 |
| snapshot、piles | 快照往返、畸形数据回滚、旧快照兼容和客方牌堆同步 |

测试直接编译项目的 `Battle.cpp`、`BattleDeck.cpp`。三个 `*_test_catalog.cpp` 提供固定的卡牌、敌人和遗物数据，编号仅用于测试。运行时无需 Cocos2d-x、游戏素材或网络。双人测试覆盖战斗逻辑和状态同步，局域网连接另行实测。
