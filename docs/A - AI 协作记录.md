# 《雾钟塔》战斗与卡牌模块 AI 协作记录

**模块负责人**　宋品宣　·　**协作工具**　OpenAI Codex　·　**代码版本**　[3d03416](https://github.com/Kongshanxuanyue/card-quest/commit/3d034169f8c391984a857668bf3899a876e1e5cc)

宋品宣负责战斗与卡牌模块，参与了大部分功能的代码编写，核对抽牌与遗物规则，并在试玩中反馈牌组查看和联机连接问题。Codex 参与方案讨论、C++ 代码生成与修改、故障排查、独立测试的编写与运行，以及文档整理。

本文按技术主题编排，时间均为北京时间（UTC+8）。**提问、反馈和讨论背景**根据会话整理，标注该轮交流的开始时间。**复盘追问和试写示例**根据代码与测试补写。每条追问旁的“关联提交”标明代码提交时间和编号，不代表提问时间。实现细节和测试结果以文首所列版本为准。

[框架与接口](#框架与接口) · [抽牌与弃牌](#抽牌与弃牌) · [出牌与结算](#出牌与结算) · [场景与联机](#场景与联机) · [测试与复现](#测试与复现)

## 框架与接口

### 01　战斗模块要从哪个目录开始读

**宋品宣 · 提问**　*2026-12-06 19:36*<br>
我负责分工文档中的战斗与卡牌部分。仓库里的 `Classes/framework` 已经提供了界面函数，战斗模块还需要实现哪些内容？

**Codex · 答复**　先读 `Classes/content/Battle.h`，确认一场战斗对外提供哪些操作。`SceneUtil.h` 负责创建按钮、标签和面板。按钮传递玩家的选择，战斗类决定这次操作能否执行，以及执行后还剩多少能量、手牌和生命值。

**复盘追问**　*关联提交 2026-12-24 22:59* · [2f493ef](https://github.com/Kongshanxuanyue/card-quest/commit/2f493ef992f45718491535098d76d03e3445442b)<br>
我想先把出牌和回合流程写通。如果还没配置好 Cocos2d-x，能否单独检查这些规则？

**Codex · 解析**　可以。用固定牌组构造 `PlayerSetup`，在测试程序中直接调用 `Setup()`、`Start()` 和 `PlayCard()`。用例能检查手牌与伤害。按钮是否对应正确的手牌位置，需要接入场景后再验证。

**代码对照**　[Battle.h](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/Battle.h#L23) · [SceneUtil.h](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/framework/SceneUtil.h#L3) · [独立测试工程](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/CMakeLists.txt#L12)

### 02　头文件里能否省略 std 前缀

**宋品宣 · 提问**　*2026-12-07 09:59*<br>
课程练习中经常使用 `using namespace std;`。在队长提供的工程骨架里，`BattleDeck.h` 和 `BattleDeck.cpp` 是否也可以这样写？

**Codex · 答复**　项目规范要求头文件避免使用 `using namespace`。这里沿用 `std::vector` 等限定名。其他文件包含这个头文件时，也会读到其中的 `using namespace` 指令，可能给后续的名称查找带来冲突。实现文件可以将简写限制在本文件或函数内。

**复盘追问**　*关联提交 2026-12-06 20:08* · [847933f](https://github.com/Kongshanxuanyue/card-quest/commit/847933f8cf5961398e294c391c119a6bfc8f6a48)<br>
如果只想在一段实现中简写 `vector`，有必要引入整个 `std` 命名空间吗？

**Codex · 解析**　可以在函数体内写 `using std::vector;`，只引入当前需要的名字。牌堆模块的头文件仍使用 `std::vector<int>`，与队长的接口保持一致。

**代码对照**　[BattleDeck.h](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/BattleDeck.h#L12) · [BattleFlow.cpp 中的局部声明](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/BattleFlow.cpp#L21)

### 03　怎样把一个抽牌类接入游戏

**宋品宣 · 提问**　*2026-12-07 10:02*<br>
队长已经在头文件里声明了战斗接口。现在 `BattleDeck` 能单独完成洗牌和抽牌，距离实际进入一场战斗还缺哪些步骤？

**Codex · 答复**　可以先沿着一张牌的去向读代码。`Setup()` 根据玩家资料建立牌堆，`Start()` 发起手牌，`PlayCard()` 处理选中的牌。`EndTurn()` 收走剩余手牌，在满足条件时结算敌方行动。单独运行牌堆测试，能确认抽出的牌和剩余数量，还看不到这些回合变化。

**复盘追问**　*关联提交 2026-12-16 23:35* · [c306ab5](https://github.com/Kongshanxuanyue/card-quest/commit/c306ab536d2d784d86dda4a6b51f98f6bb272d23)<br>
第一次接触 Cocos2d-x 时，我习惯用 `while` 循环等待输入。如果在战斗场景中一直等玩家选牌，画面和联机消息还能更新吗？

**Codex · 解析**　在游戏主线程中持续等待输入，会阻碍引擎处理后续事件。创建手牌按钮时可以先登记一个函数，玩家点击后再执行。联机期间，场景通过 `update(float)` 处理网络消息，战斗核心只在收到有效操作时推进战况。

**代码对照**　[Battle.h](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/Battle.h#L23) · [手牌按钮](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/BattleScene.cpp#L378) · [客机更新函数](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/BattleScene.cpp#L194)

### 04　重新开战时怎样避免沿用上一场的数据

**宋品宣 · 提问**　*2026-12-07 10:21*<br>
`Battle::Setup()` 怎样把传进来的资料变成一场战斗自己的数据？单人和双人用的是同一套初始化过程吗？

**Codex · 答复**　先检查玩家人数，再按席位逐个创建 `Player`。第一个席位用本场种子，第二个席位用种子加一。所有玩家准备好后，才用新状态替换旧状态。

**试写示例**　如果先清空原有玩家，再检查新资料，顺序会影响失败后的状态。

```cpp
impl_->players.clear();
if (players.empty() || players.size() > 2) {
    return;
}
```

**复盘追问**　*关联提交 2026-12-07 10:20* · [0714085](https://github.com/Kongshanxuanyue/card-quest/commit/0714085232e35db1bfb9dc5c653d45e6ef513809)<br>
这里已经对非法人数提前返回。为什么传入空列表后，原来正在进行的战斗仍然被清空了？

**Codex · 解析**　执行到 `return` 时，`clear()` 已经修改了原对象。把人数检查放到最前面，再用临时对象准备新数据。这样输入无效时原对象完全不变，从双人切回单人时也不会留下第二名玩家。

**验证**　[setup_test.cpp](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/setup_test.cpp#L38) 检查空列表和三人输入不会覆盖当前玩家，随后再验证双人开局及切回单人的结果。参见[初始化顺序](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/Battle.cpp#L376)。

### 05　进入下一场战斗时，生命值从哪里取

**宋品宣 · 提问**　*2026-12-07 23:18*<br>
我对照了冒险模块的 `Run.cpp`。它已经在创建角色时初始化生命值、牌组和遗物，战斗模块为什么还要再建立一个 `Player`？两处数据怎样衔接？

**Codex · 答复**　`Run` 保存整局冒险的进度，`Player` 保存单场战斗中的手牌、护盾和能量等状态。角色初始生命为 50，第一场结束时剩余 31。第二场开战时，`Run::MakeSetups()` 应传入 31，战斗结束后再用 `Run::SetHp()` 写回新的生命值。

**复盘追问**　*关联提交 2026-12-07 10:20* · [0714085](https://github.com/Kongshanxuanyue/card-quest/commit/0714085232e35db1bfb9dc5c653d45e6ef513809)<br>
构造函数接收的是 `const PlayerSetup&`。如果传进来的是引用，之后修改原来的资料会不会影响战斗？

**Codex · 解析**　要看成员变量保存了什么。`hp_(setup.hp)` 把生命值复制到成员变量，`deck_(setup.deck, seed)` 用传入的牌组构造本场牌堆。`const` 只限制通过该引用修改输入，数据独立来自构造时的复制。

**验证**　[setup_test.cpp](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/setup_test.cpp#L19) 在开战资料传入后将原生命值改为 3，并清空牌组与遗物。战斗角色仍保留 31 点生命、6 张牌及原有遗物。参见[Player 构造函数](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/Battle.cpp#L49)。

## 抽牌与弃牌

### 06　第一次开战要补几张牌

**讨论背景**　*相关交流 2026-12-08 10:18*<br>
`Setup()` 负责准备牌堆，`Start()` 负责发起手牌。两步分开后，需要处理手里已经有牌和重复开战两种情况。

**复盘追问**　*关联提交 2026-12-08 10:23* · [10dd6a2](https://github.com/Kongshanxuanyue/card-quest/commit/10dd6a28389917c2d4134c88ec7a99d7a40ca95b)<br>
我先调用 `DrawToHand(2)` 检查抽牌功能，随后调用 `Start()`。基础起手是五张，现在应该再抽五张还是三张？

**Codex · 解析**　此处的五张是开战时希望达到的手牌数。牌组足够且没有额外加成时，手中已有两张，只需补三张。应先比较当前张数与目标张数，再做减法，避免无符号整数在当前张数较大时得到异常大的差值。

**复盘追问**　*关联提交 2026-12-08 10:23* · [10dd6a2](https://github.com/Kongshanxuanyue/card-quest/commit/10dd6a28389917c2d4134c88ec7a99d7a40ca95b)<br>
如果再次调用 `Start()` 时手牌正好还是五张，只靠补差值，能否保证整套初始化只执行一次？

**Codex · 解析**　补差值只能限制抽牌。再次触发开战遗物或重新创建敌人仍会改变战况。`Start()` 入口检查 `started`，已开战就直接返回。

**验证**　[start_test.cpp](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/start_test.cpp#L17) 分别检查首次发牌、重复调用、已有两张牌时补到五张。[enemy_start_test.cpp](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/enemy_start_test.cpp#L26) 检查重复调用后敌人对象仍为原对象。

### 07　起手抽五张，遗物加成写在哪里

**宋品宣 · 提问**　*2026-12-08 10:25*<br>
有的角色会因初始遗物多抽两张牌。如果所有角色开局都固定抽五张，这类效果该由角色配置处理，还是在战斗开始时计算？

**Codex · 答复**　角色配置决定初始携带哪些遗物，遗物表给出触发时机和效果值。开战时对每名玩家分别计算基础张数与额外张数之和，再调用 `DrawToHand()`。

**复盘追问**　*关联提交 2026-12-10 17:44* · [6f22c3f](https://github.com/Kongshanxuanyue/card-quest/commit/6f22c3fd7506351a66023038290915e860a40cc6)<br>
如果根据角色编号直接发七张牌，第一次测试可能也会通过。怎样判断实现是否真的读取了遗物？

**Codex · 解析**　固定角色和牌组，只改变遗物。再加入一名没有抽牌加成的队友，就能同时检查效果来源和生效范围。

| 测试条件             | 预期结果              |
| ---------------- | ----------------- |
| 两人均无起手抽牌加成       | 各抽 5 张            |
| 只有第一人携带百草囊       | 第一人抽 6 张，第二人抽 5 张 |
| 单人携带额外抽 2 张的测试遗物 | 抽 7 张             |
| 再次调用 `Start()`   | 已发的手牌保持不变         |

**代码对照**　[Battle::Start](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/Battle.cpp#L397) · [Player::RelicValue](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/Battle.cpp#L85) · [relic_start_test.cpp](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/relic_start_test.cpp#L19)

### 08　牌堆还能补抽，为什么只拿到两张

**宋品宣 · 提问**　*2026-12-08 13:38*<br>
我在检查抽牌流程时发现，当前实现缺少弃牌回收。打出的牌应在效果结算后进入弃牌堆，未使用的手牌在回合结束时弃置。下一回合如果抽牌堆不足五张，应当怎样洗回弃牌并补足手牌？

**Codex · 答复**　先保留原有抽牌顺序。抽牌堆还有两张，就先取这两张，再洗回弃牌堆，继续补抽三张。如果两堆合计不足五张，只抽实际剩余的牌。

**试写示例**　为了防止抽牌数量超过剩余张数，调用方可能会提前加上以下限制。

```cpp
const auto n = std::min(count, deck_.DrawCount());
const auto drawn = deck_.Draw(n);
```

**复盘追问**　*关联提交 2026-12-08 14:38* · [a37216b](https://github.com/Kongshanxuanyue/card-quest/commit/a37216bdaebed54a9057f6d393ea23c482acfd71)<br>
假设我已经在 `Draw()` 里处理了重新洗牌，为什么按上面的写法，抽牌堆有两张、弃牌堆有四张时，仍然只能抽两张？

**Codex · 解析**　这两行代码把请求从 5 改成了 2。`Draw(2)` 取走原来的两张后，任务已经完成，自然不会进入第三次取牌。调用方应保留原始请求 `deck_.Draw(count)`，由牌堆根据两堆的总量决定实际张数。

**手算对照**　固定抽牌堆 2 张、弃牌堆 4 张，只改变请求张数。

| 请求    | 抽取过程                 | 最终抽牌堆 | 最终弃牌堆 |
| ----- | -------------------- | -----:| -----:|
| 抽 5 张 | 先取 2 张，洗回 4 张，再取 3 张 | 1     | 0     |
| 抽 2 张 | 取完即停止，无须提前洗牌         | 0     | 4     |

**验证**　[reshuffle_test.cpp](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/reshuffle_test.cpp#L20) 用 2 张抽牌和 4 张弃牌验证补抽，再用 2 张抽牌和 1 张弃牌验证恰好抽完时不会提前洗牌。

**代码对照**　[Player::DrawToHand](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/Battle.cpp#L139) · [BattleDeck::Draw](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/BattleDeck.cpp#L24)

### 09　抽牌技能会不会把自己抽回来

**讨论背景**　*相关交流 2026-12-12 19:56*<br>
重新洗牌接入后，Codex 在讨论下一步开发内容时提出了抽牌技能的结算顺序问题。

**复盘追问**　*关联提交 2026-12-13 12:51* · [4fde6fd](https://github.com/Kongshanxuanyue/card-quest/commit/4fde6fdb5529d50067261d2a40ad333f4863813e)<br>
普通牌打出后要进弃牌堆。如果我先把“抽两张”放进弃牌堆，再处理它的效果，而此时抽牌堆已经空了，会发生什么？

**Codex · 解析**　这张技能牌会参与本次洗牌，可能被自己的效果抽回。处理时先记下原手牌下标，把抽到的牌追加至手牌末尾，最后按原下标移走技能牌。追加不会改变已有元素的下标，但 `vector` 扩容可能使原先指向元素的引用失效。

**验证**　[card_draw_test.cpp](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/card_draw_test.cpp#L47) 将牌组缩小到只剩这一张技能牌。打出后应当是手牌 0 张、弃牌堆 1 张，下一回合才能把它抽回来。参见[出牌结算](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/Battle.cpp#L494)。

## 出牌与结算

### 10　地图已有敌人编号，怎样验证开战逻辑

**讨论背景**　*相关交流 2026-12-10 17:50*<br>
最初对接地图时，地图能返回敌人编号，正式敌人表还在开发中。需要先验证战斗是否能按编号创建敌人并读取首条意图。

**复盘追问**　*关联提交 2026-12-10 18:07* · [4b29515](https://github.com/Kongshanxuanyue/card-quest/commit/4b2951567e923d90fd1def8ecb61aa9564c89d0c)<br>
如果我暂时在 `Battle::Start()` 里写死敌人的生命值和攻击力，测试可以通过。等接入正式敌人表，还能据此确认编号查询正确吗？

**Codex · 解析**　把固定数值放在测试用的 `core::GetEnemy(id)` 中，保留战斗代码的正常查询过程。用 `test_attacker` 验证生命值为 30、首条意图为攻击 6，再换一个不存在的编号，确认没有误用上一场的敌人。

**复盘追问**　*关联提交 2026-12-10 18:07* · [4b29515](https://github.com/Kongshanxuanyue/card-quest/commit/4b2951567e923d90fd1def8ecb61aa9564c89d0c)<br>
敌人没有行动表和敌人编号查不到，界面都没有攻击数值。程序怎样区分两种情况？

**Codex · 解析**　先检查 `Battle::GetEnemy()` 能否返回敌人对象。对象存在但 `intent()` 为空时，敌人可以待机。编号无效、无法建立敌人对象时，战斗场景会拒绝进入。

**代码对照**　[测试敌人表](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/enemy_test_catalog.cpp#L6) · [enemy_start_test.cpp](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/enemy_start_test.cpp#L30) · [场景入口](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/BattleScene.cpp#L74)

### 11　从敌人意图推进到一轮完整战斗

**宋品宣 · 提问**　*2026-12-10 18:15*<br>
目前能够读取敌人的首条意图。要让战斗从开局一直进行到胜负，出牌、敌方行动和回合切换应该怎样衔接？

**Codex · 答复**　意图表示敌人接下来准备执行的动作。玩家仍可先使用卡牌。所有存活玩家结束回合后，敌人才执行当前意图，随后更新下一条意图。若战斗已经结束，就停止推进。

**复盘追问**　*关联提交 2026-12-10 18:27* · [d8ed01d](https://github.com/Kongshanxuanyue/card-quest/commit/d8ed01d1a4fadb37d679223ca396c65608651f01)<br>
玩家有 20 点生命，敌人准备攻击 6 点。我先出一张防御牌获得 5 点护盾。如果新一轮开始时要清空护盾，应该在哪一步清空？

**Codex · 解析**　先让护盾抵挡本轮攻击，玩家只损失 1 点生命。下一轮开始时，再按是否具有留盾效果处理剩余护盾。若在敌人攻击前清空，玩家就会损失全部 6 点生命。

**验证**　[basic_combat_test.cpp](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/basic_combat_test.cpp#L42) 检查回合切换后玩家剩余 19 点生命，能量恢复到 3，敌人下一条意图为加盾。双人攻击范围在整合后改为全体，[intent_display_test.cpp](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/intent_display_test.cpp#L19) 另行核对两名玩家的实际损失。

### 12　中毒与耗毒是否共用一套伤害结算

**宋品宣 · 提问**　*2026-12-13 12:36*<br>
中毒机制包含施加毒层、回合结算和主动耗毒三个部分。这三个环节应当按什么顺序处理？

**Codex · 答复**　普通毒伤在敌人行动前按当前层数直接扣除生命，再减少一层。耗毒牌立即消耗旧毒层，每层追加一点普通伤害，护盾可以抵消这部分伤害。

**复盘追问**　*关联提交 2026-12-13 12:56* · [b5d4e88](https://github.com/Kongshanxuanyue/card-quest/commit/b5d4e88900d2063143116d448c156b400f76cee3)<br>
敌人有 30 点生命、4 点护盾和 3 层毒。若耗毒牌本身造成 5 点伤害，本轮结束时还需要再扣 3 点毒伤吗？

**Codex · 解析**　基础伤害先消耗 4 点护盾并扣除 1 点生命。耗毒再造成 3 点伤害并清空毒层，敌人剩 26 点生命。回合结束时已没有可结算的旧毒层。

**验证**　[poison_test.cpp](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/poison_test.cpp#L37) 在出牌后和结束回合后都检查了敌方生命值。若同一批毒层被使用两次，第二次检查就会失败。

### 13　一张牌同时耗毒和施毒，应该先算哪一项

**讨论背景**　*相关交流 2026-12-13 12:36*<br>
部分测试牌能在同一次出牌中消耗旧毒层并施加新毒层。结算顺序决定新毒能否留到回合结束。

**试写示例**　先把新毒累加到敌人身上，再一次性消耗全部毒层。

```cpp
enemy.AddPoison(poison_added);
enemy.TakeDamage(enemy.ConsumePoison());
```

**复盘追问**　*关联提交 2026-12-13 12:56* · [b5d4e88](https://github.com/Kongshanxuanyue/card-quest/commit/b5d4e88900d2063143116d448c156b400f76cee3)<br>
敌人已有 4 层毒，当前牌连同遗物加成还能施加 3 层。上面的写法会消耗 7 层，为什么测试期望只消耗 4 层？

**Codex · 解析**　耗毒读取出牌前积累的毒层。先算出本次应施加的层数，暂时不写入敌人。消耗已有的 4 层后，若敌人仍存活，再加上新产生的 3 层。这样本次耗毒伤害与下一次毒伤可以分别核对。

**验证**　[combat_log_test.cpp](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/combat_log_test.cpp#L28) 检查日志中的“耗毒4，敌失血4，施毒3”。本轮结束时再扣 3 点生命，毒层降至 2。参见[耗毒与施毒顺序](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/Battle.cpp#L516)。

### 14　双人先后结束回合，怎样避免结算两次

**讨论背景**　*相关交流 2026-12-26 13:26*<br>
双人局中两名玩家可以分别结束自己的操作。毒伤和敌方行动属于整轮结算。

**试写示例**　只记录当前玩家的结束状态，接着直接结算毒伤。

```cpp
player->FinishTurn();
impl_->enemy->TickPoison();
```

**复盘追问**　*关联提交 2026-12-26 13:44* · [b455a31](https://github.com/Kongshanxuanyue/card-quest/commit/b455a31ed2cdd38d46945b320b0c3c8cf0443e0e)<br>
如果两名玩家各调用一次 `EndTurn()`，这两行就会运行两次。是否只要增加一个计数器，等两次调用后再扣血？

**Codex · 解析**　计数器还要考虑单人战斗、队友阵亡以及重复请求。直接检查玩家状态更清楚。先结束当前玩家的操作，再遍历所有席位。只要仍有一名玩家存活且尚未结束，就先返回。所有存活玩家都结束后，再处理毒伤和敌人行动。

| 操作           | 回合  | 敌人生命 | 毒层  |
| ------------ | ---:| ----:| ---:|
| 客机玩家施毒       | 1   | 57   | 4   |
| 第一人结束        | 1   | 57   | 4   |
| 第二人结束并完成整轮结算 | 2   | 53   | 3   |

**验证**　[turn_order_test.cpp](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/turn_order_test.cpp#L19) 交换双方结束顺序后得到相同结果。若第一人结束时生命值已经变为 53，就能定位到[整轮结算的触发条件](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/Battle.cpp#L554)。

### 15　回合结束时，先加护盾还是先检查力量加成

**讨论背景**　*相关交流 2026-12-19 10:33*<br>
首次整合后，战斗模块补充了遗物、留盾、力量、易伤和镜子首领的效果。以下三个主题分别核对触发顺序、伤害计算和敌人意图。

**复盘追问**　*关联提交 2026-12-19 10:45* · [2438918](https://github.com/Kongshanxuanyue/card-quest/commit/2438918c92ac51b53c53d50acf25bbb104757adb)<br>
角色有 4 点护盾，腕绳在回合结束时增加 2 点护盾，撑钟架要求护盾达到 5 点才增加 1 点力量。如果我按背包顺序处理遗物，把撑钟架排在腕绳前面，会漏掉这次加成吗？

**Codex · 解析**　会。按背包顺序逐件处理，撑钟架读到的可能仍是 4。`FinishTurn()` 先计算本次增加的护盾，再用更新后的 6 点护盾检查门槛。这样两件遗物放在什么位置，角色都能获得 1 点力量。随后敌人攻击 6 点，护盾耗尽，已经获得的力量保留。

**复盘追问**　*关联提交 2026-12-19 10:45* · [2438918](https://github.com/Kongshanxuanyue/card-quest/commit/2438918c92ac51b53c53d50acf25bbb104757adb)<br>
如果使用了“留盾”，我在新回合跳过清零后，还需要做什么？

**Codex · 解析**　在 `BeginTurn()` 中清除留盾标记。举例来说，打出测试牌获得 11 点护盾，敌人攻击 6 点，下轮保留 5 点。第二轮敌人只给自己加盾，玩家没有再次使用“留盾”。到第三轮开始时，玩家护盾应回到 0。若仍为 5，说明标记多生效了一轮。

**验证**　[turn_order_test.cpp](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/turn_order_test.cpp#L27) 检查两种结束顺序下的力量与护盾。[effects_test.cpp](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/effects_test.cpp#L34) 连续推进两轮，检查留盾效果。参见[回合开始与结束](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/Battle.cpp#L149)。

### 16　两次攻击各造成 5 点伤害，为什么易伤后合计是 14 点

**复盘追问**　*关联提交 2026-12-19 10:45* · [2438918](https://github.com/Kongshanxuanyue/card-quest/commit/2438918c92ac51b53c53d50acf25bbb104757adb)<br>
双人测试里，甲已有 4 点力量，敌人身上还有甲施加的 2 层易伤。乙没有力量，打出一张攻击两次、每次 5 点的牌。哪些加成应该计入乙的伤害？

**Codex · 解析**　力量从出牌的玩家身上读取，乙每一击的基础伤害仍为 5。易伤保存在敌人身上，两名玩家都能利用。易伤层数决定持续时间。有易伤时，每次攻击额外造成一半伤害。这里按整数计算，单次伤害为 `5 + 5 / 2 = 7`，两次共 14 点。

**复盘追问**　*关联提交 2026-12-19 10:45* · [2438918](https://github.com/Kongshanxuanyue/card-quest/commit/2438918c92ac51b53c53d50acf25bbb104757adb)<br>
如果先把两次攻击合成 10 点再计算易伤，会差在哪里？

**Codex · 解析**　合并计算会得到 `10 + 10 / 2 = 15`。每次攻击分别取整时，两次除法都会舍去小数部分。如果改用每次 6 点伤害，两种算法都会得到 18 点，测试就难以发现错误。

**验证**　[effects_test.cpp](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/effects_test.cpp#L19) 中，测试敌人基础生命为 80，双人开局调整为 152。乙攻击后敌人剩 138 点生命，敌人行动时易伤从 2 层降为 1 层。参见[单次伤害与攻击次数](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/Battle.cpp#L501)。

### 17　镜子首领模仿的是卡牌类型还是伤害数值

**复盘追问**　*关联提交 2026-12-19 10:45* · [2438918](https://github.com/Kongshanxuanyue/card-quest/commit/2438918c92ac51b53c53d50acf25bbb104757adb)<br>
甲打出技能牌后，镜子的意图显示“护盾 +6”。乙接着打出攻击牌，为什么伤害没有被这 6 点护盾挡住？

**Codex · 解析**　意图记录镜子准备在敌方阶段执行的动作。甲出牌后，镜子选中了行动表里的加盾动作，此时实际护盾仍为 0。乙随后出牌，镜子重新选择攻击动作。两名玩家都结束后，镜子只执行最后选中的动作。

**复盘追问**　*关联提交 2026-12-19 10:45* · [2438918](https://github.com/Kongshanxuanyue/card-quest/commit/2438918c92ac51b53c53d50acf25bbb104757adb)<br>
乙的牌攻击两次，镜子也会连续攻击两次吗？

**Codex · 解析**　`ReactToCard()` 只用卡牌类型选择行动。攻击牌对应攻击，其他牌对应加盾。攻击次数和伤害不会从玩家卡牌复制。这里镜子按测试行动表发动一次攻击，每名存活玩家各承受 6 点伤害，再由各自的护盾抵挡。

**代码对照**　[镜子的意图选择](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/Battle.cpp#L215) · [测试敌人行动表](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/enemy_test_catalog.cpp#L14) · [effects_test.cpp](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/effects_test.cpp#L20)

## 场景与联机

### 18　同名手牌如何绑定点击事件

**宋品宣 · 提问**　*2026-12-16 16:35*<br>
现有的 `Battle` 类已经能处理出牌。接入战斗界面时，`BattleScene` 还需要承担哪些工作？

**Codex · 答复**　场景负责绘制手牌、敌人意图和角色状态，并把玩家点击转成战斗操作。规则层完成结算后，场景再用最新状态刷新控件。

**复盘追问**　*关联提交 2026-12-16 17:24* · [bbbb14e](https://github.com/Kongshanxuanyue/card-quest/commit/bbbb14e39d3dcaf04acd1819b193595033abf2da)<br>
假设手牌编号为 `[7, 2, 7]`，我点击最右边的 7 号牌。如果按钮只传卡牌编号，程序怎样区分两张相同的牌？

**Codex · 解析**　编号用于查询卡牌定义，下标用于确定本次操作的位置。绘制最右边的按钮时，`[this, index]` 将下标 2 按值保存在回调中。玩家点击时执行 `Act(2)`。即使创建按钮的循环已经结束，回调仍保留当时的下标。

**实现细节**　[手牌绘制代码](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/BattleScene.cpp#L372) · [Refresh](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/BattleScene.cpp#L127)。当前按钮的点击回调结束后，场景才移除旧控件并重新绘制。

### 19　战斗结束后，什么时候把生命值写回冒险进度

**讨论背景**　*相关交流 2026-12-16 22:24*<br>
地图进入战斗后，战斗场景需要把结果交还给冒险流程。玩家可能在胜负确定后停留在战斗界面查看日志。

**复盘追问**　*关联提交 2026-12-16 23:35* · [c306ab5](https://github.com/Kongshanxuanyue/card-quest/commit/c306ab536d2d784d86dda4a6b51f98f6bb272d23)<br>
我把写回生命值的代码放到“领取奖励”按钮里。如果这场是首领战，或者玩家战败，角色的生命值还能更新吗？

**Codex · 解析**　这两条路径都可能绕过“领取奖励”。场景处理完一次操作后，只要 `battle_.over()` 成立，就按席位调用 `Run::SetHp()`。双人模式由主机分别写入两人的生命值。这样记录战斗结果的时机就与玩家点击哪个按钮无关。

**复盘追问**　*关联提交 2026-12-16 23:35* · [c306ab5](https://github.com/Kongshanxuanyue/card-quest/commit/c306ab536d2d784d86dda4a6b51f98f6bb272d23)<br>
既然结果已经保存到 `Run`，为什么还要给战斗场景传入 `finish_`？

**Codex · 解析**　写回生命值只更新了本局数据。玩家确认离开时，`finish_(battle_.win())` 把胜负交给外层流程。普通战或精英战胜利后进入奖励页，首领战胜利或战败后进入结算页。客机等待主机继续，避免两端分别决定跳转时机。

**代码对照**　[按席位写回生命值](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/BattleScene.cpp#L165) · [确认离开战斗](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/BattleScene.cpp#L429) · [选择后续场景](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/BattleFlow.cpp#L124)

### 20　客机出牌后，双方如何得到一致的战况

**宋品宣 · 提问**　*2026-12-16 22:24*<br>
地图已经可以进入战斗。双人模式下，一方点击手牌后，另一方是怎样得到本次出牌结果的？

**Codex · 答复**　客机发送手牌下标，主机检查出牌条件并结算，再发送最新战斗快照。客机等待确认，收到有效快照后更新画面。

**复盘追问**　*关联提交 2026-12-26 21:58* · [3d03416](https://github.com/Kongshanxuanyue/card-quest/commit/3d034169f8c391984a857668bf3899a876e1e5cc)<br>
如果读取快照时已经解析了玩家血量，直到最后才发现弃牌堆明细缺失，界面会不会显示一半新数据、一半旧数据？

**Codex · 解析**　[ApplySnapshot](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/Battle.cpp#L774) 先将新数据写入临时对象，所有字段通过校验后才替换当前状态。两条明细都缺失时可按旧格式读取张数。若只收到一条，整份快照会被拒绝。弃牌堆为空时仍可发送一条内容为空的明细。

**验证**　[snapshot_test.cpp](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/snapshot_test.cpp#L18) 检查截断消息，[piles_test.cpp](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/piles_test.cpp#L32) 检查单条缺失、重复发送和数量不符。拒绝消息后，原有战斗状态必须保持不变。

### 21　地图已选中节点，战斗却没创建成功怎么办

**讨论背景**　*相关交流 2026-12-19 23:06*<br>
新版地图在创建战斗场景前就会锁定所选节点。接入普通战、精英战和首领战时，需要考虑创建失败后的状态。

**复盘追问**　*关联提交 2026-12-23 19:06* · [3fcccb1](https://github.com/Kongshanxuanyue/card-quest/commit/3fcccb15069871404303e476e276488e8b11d8a7)<br>
如果敌人编号无效，我让战斗场景返回空指针，再画一次地图。为什么画面恢复了，玩家仍有可能无法重新选点？

**Codex · 解析**　重新绘制会再次读取 `Run` 中的选点记录。旧选择还在，地图仍会认为该节点已经锁定。在接入新版地图接口的构建中，入口先调用 `CancelFailedBattleStart()` 撤销这次选择，再创建地图场景并显示失败原因。

**复盘追问**　*关联提交 2026-12-23 19:06* · [3fcccb1](https://github.com/Kongshanxuanyue/card-quest/commit/3fcccb15069871404303e476e276488e8b11d8a7)<br>
角色生命降到 0 时也要撤销选点吗？

**Codex · 解析**　开战失败时没有产生战斗结果，允许玩家重新选择。战斗已经开始后，若所有玩家阵亡，按战败进入结算。双人局只有一人阵亡时，另一名存活玩家仍可继续。

**代码对照**　[开战条件检查](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/BattleScene.cpp#L61) · [撤销选点与重建地图](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/BattleFlow.cpp#L138) · [战斗结束条件](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/Battle.cpp#L339)

### 22　输入房间信息后未响应，故障发生在哪个阶段

**宋品宣 · 试玩反馈**　*2026-12-22 19:29*<br>
双人联机测试中，输入房间信息后窗口失去响应。问题发生在进入战斗之前，应当先检查哪个模块？

**Codex · 答复**　先区分输入文字时卡住，还是点击加入后卡住。前者从大厅输入框排查，后者检查连接过程是否阻塞主线程。仅凭窗口未响应的现象还不能确定原因。

**宋品宣 · 复测反馈**　*2026-12-23 18:09*<br>
同机双开时，手动填写测试地址可以加入，填写房间自动显示的地址却无法连接。主机选择地址的依据是什么？

**Codex · 答复**　当时版本取枚举到的第一个非回环 IPv4 地址。电脑有多张网卡时，该地址可能属于其他网络接口。同机回环连接成功，只能说明两个本机进程能够通信。跨设备测试还需要检查双方实际使用的网络。

**排查结论**　输入、加入房间、进入战斗是三个不同阶段。复测中还出现过客户端能够准备、主机随后退出的情况，应与输入阶段的未响应分开记录。

### 23　查看完整牌组能否同时解决战斗存档

**宋品宣 · 试玩反馈**　*2026-12-23 18:24*<br>
战斗中只能看到牌堆数量，无法确认牌组里还有哪些牌。游戏中途退出后也不能从这一场战斗继续。这两项功能需要保存的数据有什么区别？

**Codex · 答复**　查看牌组时，玩家需要知道每种牌还剩几张。继续战斗还要恢复手牌位置、真实抽牌顺序、弃牌堆、随机数生成器状态和当前回合进度。联机界面接收的战况只包含展示所需的数据。

**复盘追问**　*关联提交 2026-12-23 19:12* · [7143b12](https://github.com/Kongshanxuanyue/card-quest/commit/7143b12ec93cdf976ce6718fe1cd3b5ed8748fcd)<br>
我想把同名牌放在一起显示。如果直接对抽牌堆排序，返回战斗后下一张牌还会相同吗？

**Codex · 解析**　直接排序会改变牌堆中卡牌的位置。可以复制一份牌堆，对副本排序并统计数量。界面读取排序后的副本，实际抽牌继续使用原容器。

**实现范围**　提交 `7143b12` 增加了[战斗牌组查看](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/BattleScene.cpp#L284)，支持抽牌堆、弃牌堆和完整牌组。[牌堆查询函数](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/BattleDeck.cpp#L7)只排序副本。这项改动没有实现中途存档。

### 24　同机双开通过后，怎样验证两台电脑能够联机

**宋品宣 · 提问**　*2026-12-25 23:30*<br>
和另一名同学在两台电脑上进行局域网联机时，加入房间的一方应该填写哪个 IP 地址？

**Codex · 答复**　填写创建房间的电脑在双方所连局域网中的 IPv4 地址。两人连接同一无线网络时，先核对主机无线网卡的地址。回环地址始终指向当前电脑，换到另一台电脑上输入，就会连接那台电脑自己。

**宋品宣 · 提问**　*2026-12-26 11:13*<br>
能否让 Codex 接入我当前的局域网，作为第二台电脑参加联机测试？

**Codex · 答复**　当前会话可以使用本机上的程序，没有另一台已接入该局域网的独立电脑。同一台电脑启动两个进程，可以检查建房、加入和消息收发。验证跨设备连接仍要用另一台电脑实际加入。

**复测要点**　两端进入同一场战斗后，先由客机出牌，核对双方显示的敌人生命值。随后让两人依次结束回合，检查第一人结束时回合数保持不变，第二人结束后双方才同时进入下一轮。

### 25　双人模式的“攻击 6”会打到谁

**讨论背景**　*相关交流 2026-12-26 14:43*<br>
整合评审中需要核对敌人意图与实际受击范围。双人战斗只显示“攻击 6”时，玩家很难判断自己是否需要防御。

**复盘追问**　*关联提交 2026-12-26 21:58* · [3d03416](https://github.com/Kongshanxuanyue/card-quest/commit/3d034169f8c391984a857668bf3899a876e1e5cc)<br>
如果我直接在 `IntentText()` 返回的文字前加上“全体”，除了界面还有哪些地方会改变？

**Codex · 解析**　战斗快照也使用 `IntentText()`。直接改它会连同发送给客机的内容一起改变。界面可以调用 `IntentDisplay(player_count)`，仅在双人局且当前动作为攻击时补上“全体”。单人仍显示“攻击 6”，加盾、强化和待机的描述也保持原样。

**复盘追问**　*关联提交 2026-12-26 21:58* · [3d03416](https://github.com/Kongshanxuanyue/card-quest/commit/3d034169f8c391984a857668bf3899a876e1e5cc)<br>
主机和客机显示相同，能否说明攻击范围已经正确？

**Codex · 解析**　还要核对实际受击结果。让两名无护盾的玩家都结束回合，分别比较攻击前后的生命值。两人都应减少 6 点。只核对界面文字，无法发现实际结算只打中一人的问题。

**验证**　[intent_display_test.cpp](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/intent_display_test.cpp#L19) 同时检查快照中的“攻击 6”、两端显示的“全体攻击 6”和两名玩家的生命值变化。参见[意图显示函数](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/Battle.cpp#L257)。

## 测试与复现

### 26　固定种子能否回放玩家的全部操作

**宋品宣 · 提问**　*2026-12-26 15:10*<br>
同一种子复测能够重现每一局的所有操作吗？它能验证到哪一步？

**Codex · 答复**　种子确定随机数生成器的初始状态。两局即使初始牌组和种子相同，只要其中一局多使用一张抽牌技能，后续手牌就可能不同。完整回放还需要相同的规则版本、初始数据和按顺序记录的操作。

**复盘追问**　*关联提交 2026-12-26 13:44* · [b455a31](https://github.com/Kongshanxuanyue/card-quest/commit/b455a31ed2cdd38d46945b320b0c3c8cf0443e0e)<br>
如果目标只是验证“查看牌组不会改变战斗”，两场战斗应当保持哪些条件相同，又该让哪个操作不同？

**Codex · 解析**　两局都用相同的 12 张牌和种子 `1226`，每轮都打出第一张手牌，然后结束回合。只在其中一局反复查看牌堆。每轮在出牌前、出牌后和回合结束后比较两局快照。

**验证**　[replay_test.cpp](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/replay_test.cpp#L8) 连续运行 8 轮，共比较 24 次。用例检验的是上述操作序列中牌堆查询对战况的影响，未记录或回放真实玩家的整局操作。

### 27　非法出牌后，为什么还要核对下一手牌

**讨论背景**　*相关交流 2026-12-26 13:26*<br>
战斗核心的独立测试需要覆盖能量不足、手牌下标越界和重复结束回合等情况。

**复盘追问**　*关联提交 2026-12-26 13:44* · [b455a31](https://github.com/Kongshanxuanyue/card-quest/commit/b455a31ed2cdd38d46945b320b0c3c8cf0443e0e)<br>
能量不足时，手牌和能量都没有变化，能否据此判断出牌失败没有影响战斗？如果起手抽不到高费牌，测试怎么办？

**Codex · 解析**　单看当前手牌会漏掉牌堆顺序的变化。可以用同一种子建立两场战斗，只让其中一场尝试非法操作。两局随后依次结束双方回合，再对比包含新手牌的快照。

为了稳定触发能量不足的分支，测试牌组包含 5 张耗费 4 点能量的牌和 4 张其他牌。起手抽 5 张，至少有 1 张高费牌，而玩家只有 3 点能量。

**验证**　[rejected_actions_test.cpp](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/rejected_actions_test.cpp#L9) 检查失败返回值、错误信息、当前快照和换轮后的快照。该用例与同种子复测、双人回合顺序测试一起加入独立测试工程。

### 28　战斗持续一千轮，客机还需要收到全部日志吗

**复盘追问**　*关联提交 2026-12-26 21:58* · [3d03416](https://github.com/Kongshanxuanyue/card-quest/commit/3d034169f8c391984a857668bf3899a876e1e5cc)<br>
主机每次同步都把开战以来的日志重新发一遍。回合越来越多，怎样控制消息大小，同时避免客机只收到半行文字？

**Codex · 解析**　从最新一行向前累加每条日志及分隔符所占的字节数。再加一条就会超过 16 KiB 时停止，随后按原先的时间顺序发送选中的完整记录。这个限制只针对快照里的历史日志，主机仍保留全部记录。

**复盘追问**　*关联提交 2026-12-26 21:58* · [3d03416](https://github.com/Kongshanxuanyue/card-quest/commit/3d034169f8c391984a857668bf3899a876e1e5cc)<br>
假设客机原来看到 40 条日志，这次删掉最早一条，又加入最新一条。能否因为条数仍是 40，就认定刚才的操作没有生效？

**Codex · 解析**　相同的条数可能对应不同内容。客机还要检查回合、自己的结束状态、牌堆张数和战斗结果。若只有队友刚刚出牌，日志内容会变化，客机仍应等待自己那次操作的结果。

**验证**　[combat_log_test.cpp](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/combat_log_test.cpp#L55) 让两名玩家面对待机敌人连续结束 1000 轮。客机收到快照后处于第 1001 回合，日志比主机短，逐条倒序比对时与主机末尾一致。参见[日志截取](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/Battle.cpp#L761)和[客机等待与刷新](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/BattleScene.cpp#L199)。

### 验证范围

2026 年 12 月 27 日，[独立测试工程](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/CMakeLists.txt#L12)的 18 项 Release 测试全部通过。测试直接调用战斗核心，覆盖卡牌规则、回合推进和快照读写。窗口操作和跨设备网络连接仍需分别验证。完整接口及场景时序见[模块设计报告](https://github.com/Kongshanxuanyue/card-quest/blob/5094eef4fcc7b6604910c8449e0446d3c249ef55/docs/A%20-%20%E6%88%98%E6%96%97%E4%B8%8E%E5%8D%A1%E7%89%8C.md)。
