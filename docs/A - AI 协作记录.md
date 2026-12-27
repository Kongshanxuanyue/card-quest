# 《雾钟塔》A 模块 AI 协作记录

**模块负责人** 宋品宣 · **开发工具** OpenAI Codex · **代码版本** [3d03416](https://github.com/Kongshanxuanyue/card-quest/commit/3d034169f8c391984a857668bf3899a876e1e5cc) · [战斗与卡牌模块设计](A%20-%20战斗与卡牌.md)

宋品宣提出玩法与联调问题，确定开发顺序。Codex 参与编写和调试战斗核心（`Battle`、`Player`、`Enemy`、`BattleDeck`）、场景与流程（`BattleScene`、`BattleFlow`）、联机快照读写（`Battle`、`BattleWire.h`），并编写和运行[战斗独立测试](https://github.com/Kongshanxuanyue/card-quest/tree/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle)。

本文按开发顺序收录 2026 年 12 月 6 日至 26 日的 31 组对话节选。带姓名和日期的引文摘自项目会话，日期采用北京时间。引文省略了部分上下文、链接和列表符号，保留当时的判断。引文后的说明结合提交版本补充验证结果及后续变更。引擎入门和边界分析中的模拟问答单独标注，不计入原始对话。

[项目入门](#项目入门) · [接口与分工](#接口与分工) · [战斗规则](#战斗规则) · [场景与整合](#场景与整合) · [联机排查与试玩反馈](#联机排查与试玩反馈) · [测试与交付](#测试与交付) · [边界情况推演](#边界情况推演)

## 项目入门

### 从仓库目录找到战斗模块

最初查阅的是 `Classes/framework` 目录和小组分工文档。

> **宋品宣**　2026-12-06
>
> 你读取一下，这是小组作业项目，看看里面都有什么我该干什么，文档里写的第一部分是我负责的
>
> **Codex**
>
> 你发的目录只有两个头文件，都归 D。你写战斗界面时会用 `SceneUtil.h` 里的按钮、标签、面板和大手牌接口。

查阅 A 模块时，从 [Battle.h](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/Battle.h#L23) 进入。D 模块提供的 [SceneUtil.h](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/framework/SceneUtil.h) 声明了界面组件。后续实现手牌按钮时，两部分通过点击回调连接。

### 初识 Cocos2d-x（模拟问答）

以下问答根据项目初期的学习背景补写，示例取自后期完成的战斗场景。

**问**　以前写的 C++ 程序都是从 `main()` 进入循环，读入一个数字再处理一次。用 Cocos2d-x 写卡牌游戏，程序在哪里等玩家出牌？

**答**　Cocos2d-x 是这个项目使用的 C++ 游戏引擎。引擎持续处理输入并绘制画面。地图和战斗各自对应一个场景，场景可以包含手牌按钮、血条和文字。地图选点成功后，[流程代码](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/BattleFlow.cpp#L138)创建战斗场景，再由 [Director](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/BattleFlow.cpp#L29) 切换当前场景。战斗场景把点击时要执行的函数交给按钮，引擎收到点击后调用这个函数。等待玩家操作期间，画面仍能刷新，联机场景也能继续处理消息。

**追问**　如果手里有两张同名牌，我点的是第二张，按钮怎么知道要移走哪一张？

**答**　[手牌绘制代码](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/BattleScene.cpp#L372)里有两个整数。`id` 表示牌的种类，`index` 表示它在这手牌里的位置。假设手牌为 `[7, 2, 7]`，两张 7 号牌的下标分别是 0 和 2。创建第三个按钮时，`[this, index]` 保存当时的下标 2，点击后调用 `Act(2)`。这样即使循环已经结束，按钮仍知道自己对应哪个位置。

### 用一副牌验证第一次提交

> **宋品宣**　2026-12-06
>
> 我还什么都没做，你先做个最简单的功能看看能不能提交
>
> **Codex**
>
> 这次只做了**固定种子洗牌和抽牌**。本地 C++ 测试确认，同一副牌用同一个种子会抽出相同的顺序，牌堆不足时只抽剩余的牌，抽空后返回空结果。

第一笔提交 `847933f` 将洗牌和抽牌封装在 [BattleDeck](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/BattleDeck.cpp#L19) 中。假设洗牌后容器中的编号为 `[11, 13, 12]`，从末尾连续取两次，返回 `[12, 13]`，容器只剩 `[11]`。这个阶段还没有弃牌回收。

### 约定代码的写法和讲解方式

> **宋品宣**　2026-12-06
>
> 以后我让你写代码啊，尽量用我能看懂的，比如说这学期程序设计范式或者数据结构学过的，如果说有比如说stl这种的函数你写了一个我不认识那没关系用就行了，但是不要用那些我完全没接触过的概念，尽量
>
> **Codex**
>
> STL 该用就用。遇到你可能没见过的函数，我会简单说一下它在这段代码里做什么。确实需要用到新概念时，我会解释为什么需要它，以及代码是怎么跑的。

### 头文件里能否使用 using namespace std

> **宋品宣**　2026-12-07
>
> 你那个代码能用using namespace std吗，一切先听队长的，以队长的那个骨架和接口为准
>
> **Codex**
>
> `BattleDeck.h` 里不能用 `using namespace std;`，队长的 README 明确规定头文件里不要写 `using namespace`。`BattleDeck.cpp` 里语法上可以用，README 也没有禁止。

共享头文件会被多个源文件包含。在头文件中引入整个命名空间，会影响包含它的其他代码。[BattleDeck.h](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/BattleDeck.h) 对标准库类型保留 `std::` 前缀。

### 一个抽牌类离可玩的游戏还有多远

> **宋品宣**　2026-12-07
>
> 解释一下你都写了什么，还有在我负责的东西里面队长写的那些骨架和接口都是什么意思，我看你就写了个类，那就能跑起来游戏吗
>
> **Codex**
>
> **单靠我写的这个类，还跑不起来游戏。** 我提交的是战斗里的一小块：给定一副牌和一个种子，把牌洗好，再按顺序抽出来。它已经单独编译和测试过，还没接进队长定义的 `Battle::Start()`。
>
> 你主要看两个头文件。**`Types.h` 约定大家传什么数据，`Battle.h` 约定你的战斗类能做什么。**

沿着一次单人操作可以查到三层代码。[手牌按钮](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/BattleScene.cpp#L378)接收点击，[Battle::PlayCard](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/Battle.cpp#L453)检查能量并执行卡牌效果，需要抽牌时才进入 [BattleDeck::Draw](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/BattleDeck.cpp#L24)。单独测过抽牌类，只能确认最后一步的行为。

## 接口与分工

### 战斗与冒险如何交接角色数据

> **宋品宣**　2026-12-07
>
> 先做第一项，而且我觉得A和B其实区分不太开，我的内容很多也需要B的函数和类
>
> **Codex**
>
> 开战前，B 的 `Run::MakeSetups()` 把冒险里保存的血量、牌组和遗物整理成 `PlayerSetup`，再交给 A 的 `Battle::Setup()`。战斗中由 A 处理出牌、扣血和回合。打完后，再通过 B 的 `Run::SetHp()` 把剩余血量写回冒险，奖励和地图推进也走 `Run` 的接口。

[战斗入口](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/BattleScene.cpp#L59)读取冒险数据，[初始化函数](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/Battle.cpp#L376)为每个席位创建独立的战斗状态。角色在战斗中受到的伤害由战斗模块记录，战斗结束后再由[场景逐人写回生命值](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/BattleScene.cpp#L165)。

### 读懂构造函数中的引用和复制

> **宋品宣**　2026-12-07
>
> 所以你怎么写的，怎么实现的，详细讲解到我能懂的程度
>
> **Codex**
>
> 这里 `const PlayerSetup&` 的意思是构造函数可以直接**读**传进来的资料。`Player` 里的血量、遗物和牌堆都由它自己保存，所以之后战斗里扣血、抽牌时，B 那边保管的冒险资料不会跟着一起变。

[Player 构造函数](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/Battle.cpp#L49)通过只读引用接收资料，再把需要的值保存到成员变量中。能否独立修改取决于成员如何保存数据，单凭参数前面的 `const` 不能保证数据独立。

[setup_test.cpp](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/setup_test.cpp#L19) 在初始化后将传入角色的生命值改为 3，清空传入的牌组和遗物。战斗中的角色仍有 31 点生命、6 张牌和原有遗物。这验证了开战后修改输入数据不会改变场上的角色。

### 对照队友的 Run.cpp 区分两次初始化

提问附有队友提交的 `Run.cpp` 片段，其中包含 `MakeRunPlayer`、`NewGame` 和 `SetCharacter`。

> **宋品宣**　2026-12-07
>
> 这个是不是
>
> **Codex**
>
> **他开的是整局冒险，你准备的是其中一场战斗。** 比如战士开局有 50 血，打完第一场还剩 31 血。B 的 `RunPlayer` 应该记下这 31 血。

最容易混淆的是“创建角色”和“进入下一场战斗”。第一次建角色时可以使用满血，第二次进战斗时若重新从角色定义取满血，上一场受到的伤害就会消失。[战斗场景](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/BattleScene.cpp#L59)从 `Run::MakeSetups()` 取得当前值。

### 在 GitHub 上读懂代码差异

> **宋品宣**　2026-12-08
>
> 这个夹在代码里的@@是什么啊
>
> **Codex**
>
> `@@` 是 GitHub 在**提交差异页面**里加的标记，用来告诉你下面这段代码在新旧文件里各从哪一行开始。它不会出现在 `.cpp` 文件中。

原对话中的示例为 `@@ -35,10 +36,24 @@`。旧文件从第 35 行起显示 10 行，新文件从第 36 行起显示 24 行，两边都包含未改动的上下文。

## 战斗规则

### 起手张数由谁决定

> **宋品宣**　2026-12-08
>
> 似乎静默猎手有默认遗物手牌变七张，这个是我要考虑的么
>
> **Codex**
>
> 在 `Battle::Start()` 里，遍历每位玩家自己的遗物，把符合条件的额外抽牌数加到基础 5 张上，再调用 `DrawToHand()`。双人时，额外的牌只发给持有遗物的人。

提问中的角色是玩法参照。《雾钟塔》在[开战时](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/Battle.cpp#L397)按席位读取遗物的触发条件和加成值。[relic_start_test.cpp](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/relic_start_test.cpp#L19) 中，携带百草囊的玩家起手 6 张，队友 5 张。再次调用 `Start()` 后，测试确认持有者的起手牌与首次相同，抽牌堆仍余 3 张。额外抽 2 张的测试遗物 `bonus_two` 用于验证 7 张起手。

### 抽牌堆只剩两张时，为什么补不满五张

> **宋品宣**　2026-12-08
>
> 每次抽五张，打出去的牌直接进入弃牌堆，然后没打出去的手牌在回合结束之后进入弃牌堆，下一个回合再从抽牌堆里抽五张……我看你现在写的似乎没有重新洗牌功能
>
> **Codex**
>
> `Player::DrawToHand()` 目前会按**当前抽牌堆**的张数提前截断请求。比如想抽 5 张，剩 2 张时它只会向 `Draw()` 要 2 张。加上重新洗牌后，要让 `Draw()` 自己处理能抽多少。

[手牌层](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/Battle.cpp#L139)只预留存储空间，把请求的 5 张原样传给[牌堆](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/BattleDeck.cpp#L24)。[reshuffle_test.cpp](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/reshuffle_test.cpp#L20) 从抽牌堆剩 2 张、弃牌堆有 4 张的状态开始。先拿走原来的 2 张，再洗回 4 张并补抽 3 张，最后抽牌堆剩 1 张。若恰好只要 2 张，弃牌堆保持原样，直到下次需要抽牌。

### 依据队友的配置修正预期

> **宋品宣**　2026-12-08
>
> 谢柯和杨舸帆分别负责D和B，他们今天又有新的提交，你看看
>
> **Codex**
>
> D 表里已经有「百草囊」，效果是**开战多抽 1 张**。这版还没把它配进雾药师的初始遗物。因此你写 `Start()` 时，应该读取玩家实际持有的遗物和表里的 `value`。

这里区分了三个数据来源。角色配置决定带什么遗物，遗物表决定每件的触发条件和数值，[Player::RelicValue](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/Battle.cpp#L85)只累计本角色实际持有、触发时机和效果均匹配的条目。

### 敌人显示“攻击 6”以后，什么时候扣血

> **宋品宣**　2026-12-10
>
> 你接下来会做什么，做不只是首条意图，而是完整战斗吗
>
> **Codex**
>
> 玩家结束回合时弃掉剩余手牌，敌人执行当前意图，然后切到下一条。比如它这轮攻击 6，下轮准备加盾 4。

[basic_combat_test.cpp](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/basic_combat_test.cpp#L42) 中，玩家以 20 点生命、3 点能量开局。先攻击，敌人从 30 血降到 24 血。再防御，玩家获得 5 点护盾。直到结束回合，敌人的 6 点攻击才生效，玩家剩 19 血。下一轮界面显示的意图变成加盾，玩家能量恢复到 3 点。

### 把出牌、回合和胜负接到一起

> **宋品宣**　2026-12-10
>
> 三个一起完成吧
>
> **Codex**
>
> 双人时，所有存活玩家结束回合后敌人才行动，基础攻击暂定打第一位存活的玩家。
>
> **胜负**在敌人血量归零时判胜，全部玩家阵亡时判负。战斗结束后拒绝继续操作。

**规则变更**　初版先攻击一人，整合时改为攻击所有存活玩家。终版[显示函数](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/Battle.cpp#L257)在双人界面显示“全体攻击 6”，网络快照仍使用“攻击 6”。[intent_display_test.cpp](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/intent_display_test.cpp#L19) 同时检查了主客机的显示文字、快照字段和两名无护盾玩家各损失 6 点生命的结果。

### 抽牌技能何时进入弃牌堆

> **宋品宣**　2026-12-12
>
> 你下一步要做什么
>
> **Codex**
>
> 打出「抽 2 张」的牌时，如果抽牌堆只剩 1 张，就先抽这 1 张，再洗回弃牌堆补 1 张。正在结算的技能牌要等抽完才进弃牌堆，避免这次就把自己抽回来。

[出牌结算](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/Battle.cpp#L494)先将抽到的牌追加到手牌末尾，再按原下标移走技能牌。[card_draw_test.cpp](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/card_draw_test.cpp#L47) 将牌组缩减到只剩这一张技能牌。打出后手牌应为空，弃牌堆应有 1 张牌。下一回合才能重新抽到它。若提前把技能牌放进弃牌堆，这个用例会在出牌后立即失败。

### 回合毒伤与主动耗毒如何结算

> **宋品宣**　2026-12-13
>
> 做，把**中毒施加、回合结算和耗毒**  做了，做之前看看队友们有没有新的更新
>
> **Codex**
>
> **回合结算**按当前毒层直接扣血，再减 1 层。敌人被毒死就跳过它的行动。
>
> **耗毒**清空旧毒层，每层追加 1 点出牌伤害，这部分按普通伤害处理护盾。

[poison_test.cpp](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/poison_test.cpp#L37) 中，敌人有 30 点生命、4 点护盾和 3 层毒。打出基础伤害为 5 的[耗毒牌](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/Battle.cpp#L516)，护盾抵消 4 点，基础伤害扣除 1 点生命，耗毒再扣除 3 点。敌人剩 26 点生命、0 层毒，本轮结束时不再扣血。

双人战斗还需要区分个人结束和整轮结束。[EndTurn](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/Battle.cpp#L554) 检查是否仍有存活玩家尚未结束。[turn_order_test.cpp](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/turn_order_test.cpp#L19) 分别让主机和客机先结束，得到相同的结算结果。

| 操作完成后 | 当前回合 | 敌人生命 | 中毒层数 |
| --- | ---: | ---: | ---: |
| 客机玩家施毒 | 1 | 57 | 4 |
| 第一名玩家结束 | 1 | 57 | 4 |
| 第二名玩家结束，敌人行动完毕 | 2 | 53 | 3 |

## 场景与整合

### 从战斗规则到可点击的场景

> **宋品宣**　2026-12-16
>
> 队长要求今天把战斗界面相关的内容，你看看是什么意思，在此之前先看队友的更新
>
> **Codex**
>
> 我们之前写的 `Battle` 类负责算规则。`BattleScene` 负责把这些规则接到玩家看得见、点得到的界面上。从地图点进战斗后，能看到手牌、血量、格挡、能量和敌人意图。点牌调用 `PlayCard()`，点结束回合调用 `EndTurn()`，界面随结果刷新，打完进入奖励或结算。

[单机点击流程](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/BattleScene.cpp#L138)从 `Act(index)` 进入 `Resolve(0, index)`。出牌时执行 `PlayCard`，结束回合按钮传入负数，改为执行 `EndTurn`。[Refresh](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/BattleScene.cpp#L127) 通过 `scheduleOnce` 延后移除旧控件，等当前点击回调结束再重绘。`refreshing_` 用于防止重复安排刷新。

### 第一版界面怎样验收

> **宋品宣**　2026-12-16
>
> 你先把战斗界面写出来提交了吧
>
> **Codex**
>
> **已经实际运行测试**，成功打败史莱姆并进入选牌界面，也验证了六张起手牌和战斗失败流程。

战斗胜利是规则层的结果，点击“领取奖励”涉及场景切换。[结算按钮](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/BattleScene.cpp#L434)调用 `finish_` 回调，[Finish](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/BattleFlow.cpp#L124)根据胜负和所在楼层选择奖励页或结算页。单独检查 `win()` 无法覆盖这段流程。

### 联机出牌由哪一端计算伤害

> **宋品宣**　2026-12-16
>
> 整合地图入口吧，双人联机同步是什么？你也可以做
>
> **Codex**
>
> 假设你是主机，杨同学是客户端。他打出一张攻击牌时，电脑会把出牌指令发给你，由你的电脑计算伤害，再把最新战况发送给他。这样双方看到的敌人血量就能保持一致。

[客机](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/BattleScene.cpp#L138)发送所选手牌的下标，等待主机确认。主机校验出牌条件、计算伤害，再将战斗状态发给客机。[snapshot_test.cpp](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/snapshot_test.cpp#L18) 用第二个战斗对象读取快照，验证它无法直接出牌或结束回合。收到截断的消息时，[快照读取函数](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/Battle.cpp#L774)拒绝更新，保留上一份有效状态。

### 整合后核对卡牌效果和消息处理

> **宋品宣**　2026-12-19
>
> 你是做到哪一步了，说一下
>
> **Codex**
>
> - 镜子首领根据玩家出牌改变意图。
> - 新增状态的界面显示和联机同步。
> - 保留队长新增的 `TakeIf()` 消息处理机制。

**敌人意图**　[镜子首领](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/Battle.cpp#L215)根据最后打出的牌种类切换意图，数值从敌人的行动表读取。[effects_test.cpp](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/effects_test.cpp#L15) 中，第一名玩家出技能后意图为“护盾 +6”，另一名玩家接着出攻击牌，意图改为“攻击 6”。因此界面要在每次出牌后更新。

**联机消息**　若一次收到战斗状态和奖励消息，[客机更新函数](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/BattleScene.cpp#L194)先用 `TakeIf` 读取 `STATE`，遇到 `REWARD` 或 `RESULT` 后交给后续流程。这样战斗结束时，奖励数据仍能抵达处理它的场景。

### 新地图的战斗入口

> **宋品宣**　2026-12-19
>
> 可以可以，先适配地图吧
>
> **Codex**
>
> 地图适配代码已在本地完成，9 项地图测试全部通过，8 层快速模式和 15 层完整版均已实际通关。

适配还要处理开战失败。新地图会先锁定玩家选中的节点。若无法创建战斗场景，[地图入口](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/BattleFlow.cpp#L138)在支持新版节点协议的工程中调用 `CancelFailedBattleStart()`，再重建地图并显示错误，否则玩家可能停在无法重新选点的页面。地图适配于 12 月 23 日提交，编号为 `3fcccb1`。

## 联机排查与试玩反馈

### 定位加入房间时的卡死

> **宋品宣**　2026-12-22
>
> 昨天晚上我测试双人联机发现不行，一输入房间号就卡死未响应，这个怎么解决，是我负责的问题吗
>
> **Codex**
>
> `connect()` 是阻塞式连接函数。如果连接不上主机，它可能长时间卡住游戏主线程，导致窗口显示未响应。
>
> 如果你是刚输入文字、还没点击加入就卡死，则需要检查大厅的 `EditBox` 输入框。

排查时先记录窗口失去响应的操作位置。输入文字、点击加入、客户端进入房间和进入战斗分别对应不同阶段。当时的阻塞连接是待验证的原因，只有点击加入后才会走到这条连接路径。输入阶段的问题应先检查大厅控件。

### 复测时区分未响应和闪退

> **宋品宣**　2026-12-23
>
> 队长改了，你再试试呢
>
> **Codex**
>
> - IP 输入、加入房间正常。
> - 客户端可以选角色并准备。
> - 主机两次发生闪退，异常代码均为 `0xc0000005`。

复测版本已能进入准备阶段。主机进程退出与输入框失去响应是两种现象。异常代码能说明发生了访问冲突，具体出错位置仍需结合调用栈确认。该记录描述的是当次测试版本。

### 同机能加入，为什么换成房间显示的地址就失败

> **宋品宣**　2026-12-23
>
> 可以了，但是我创建房间之后他给我生成的ip不是你给的这个啊，只有填你这个才行，填他生成的那个不行，为什么
>
> **Codex**
>
> 我看了源码中的 `GetLocalIPv4()`，它直接选择第一个非回环 IPv4 地址。

同机双开可以通过本机回环地址通信。两台设备联机时，需要选择另一台设备能够访问的主机网卡地址。电脑同时启用多个网络接口时，枚举顺序无法说明对方连接的是哪个网络。这项排查针对大厅显示的地址，发生在战斗场景启动之前。

### 战斗中能否查看牌组并保存进度

> **宋品宣**　2026-12-23
>
> 还有为何呢么看不了我的牌组有什么牌？这个又是谁该解决的，还有中途无法保存并退出，只能全部关掉再重进，这又是谁的部分
>
> **Codex**
>
> - **点击抽牌堆**，查看剩余卡牌，隐藏实际抽取顺序。
> - **点击弃牌堆**，查看已经弃掉的卡牌。
> - **查看完整牌组**，显示本局拥有的全部卡牌。
>
> 虽然我们已经实现了 `Battle::Serialize()`，但它主要服务于联机同步，抽牌堆和弃牌堆只记录了数量，无法完整恢复战斗。

后续提交 `7143b12` 增加了[战斗牌组查看](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/BattleScene.cpp#L284)。界面按种类统计并分页，完整牌组包含手牌、抽牌堆和弃牌堆。[新版快照](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/Battle.cpp#L755)增加了客方两堆的卡牌明细，排序后的编号可以回答“还剩什么牌”，但没有记录接下来的真实抽取顺序和随机数生成器状态。仅凭这份显示数据无法继续一场中断的战斗。

## 测试与交付

### 分支上已有的改动是否进入整合版

> **宋品宣**　2026-12-24
>
> 马上就要提交了，还有什么我需要做的吗，或者是我需要提醒队员的，你可以看一眼他们今天有没有提交
>
> **Codex**
>
> 我刚刚实际验证了，你的两笔提交可以依次应用到队长的集成源码，而且合入后的十个战斗源码文件与我们之前测试通过的版本完全一致。

当时核对的两笔提交是地图适配 `3fcccb1` 和牌组查看 `7143b12`。核对时将改动应用到整合源码的本地副本，再对照战斗文件。这个结果用于判断可否整合，主分支是否已包含改动仍以实际合并记录为准。

### 将独立测试随代码交付

> **宋品宣**　2026-12-24
>
> 可以，你把战斗核心独立测试提交了吧
>
> **Codex**
>
> 新增了独立测试工程，包含 13 项测试、测试数据和运行说明。

[独立测试工程](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/CMakeLists.txt#L12)直接编译 `Battle.cpp`、`BattleDeck.cpp`，配合固定的卡牌、敌人与遗物测试数据运行。测试程序直接调用战斗接口，无需启动 Cocos2d-x 窗口。按钮点击和页面跳转则需要另外运行游戏验证。

### 同机双开与双机联调的区别

> **宋品宣**　2026-12-26
>
> 想在两个主机上运行，你能连上我的网络吗？
>
> **Codex**
>
> 之前的双开测试也是在你这台电脑上完成的。
>
> 我虽然具备联网能力，但无法直接加入你的 Wi-Fi，充当第二台电脑。

同一进程中的两个战斗对象可以验证快照读写。同一台电脑启动两个游戏进程，还可以检查大厅、指令发送和场景切换。跨设备可达性需要两台设备实际连接后才能确认。

### 整合前选择答辩演示内容

> **宋品宣**　2026-12-26
>
> 下午要整合了，后天要答辩了，你把测试和文档写写吧
>
> **Codex**
>
> 后天答辩前，建议你重点看我写的那两页 PDF，尤其是抽牌洗牌、双人回合结算和战斗快照这三个部分。

| 阶段 | 提交 | 独立测试数 | 新增验证内容 |
| --- | --- | ---: | --- |
| 12 月 24 日 | `2f493ef` | 13 | 开战、牌堆、出牌、状态效果、胜负和快照等基础用例 |
| 12 月 26 日 | `b455a31` | 16 | 同种子复测、非法操作、双人结束次序 |
| 12 月 26 日 | `3d03416` | 18 | 敌人意图显示和长战斗日志 |

### 固定种子能否还原整局操作

> **宋品宣**　2026-12-26
>
> 你今天的这个说什么种子复测，是能复现每一局的所有行动吗
>
> **Codex**
>
> 但是，如果你第一局打出了抽两张牌的卡，第二局没有打，那么后续的手牌就可能发生变化。
>
> 种子控制随机性，玩家的选择仍然由玩家决定。

[replay_test.cpp](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/replay_test.cpp#L8) 以相同的 12 张牌和种子 `1226` 启动两场战斗。两局每轮都打出第一张手牌并结束回合，只有其中一局查看牌堆。测试连续运行 8 轮，每轮在出牌前、出牌后和结束回合后各比较一次快照。

[牌堆查询函数](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/BattleDeck.cpp#L7)复制牌堆后对副本排序，实际抽牌顺序保持不变。上述 24 次比较检验了查看牌堆是否会影响后续战斗。要重放一场真实对局，还需保留初始状态、规则版本和玩家操作顺序。

### 整理仓库中的模块设计文档

> **宋品宣**　2026-12-26
>
> 你要写的是一款游戏的软件项目说明，你得想正规开发者在GitHub上提交的那样，就像正规软件公司会写的那样去写
>
> **Codex**
>
> 保留了类关系图和联机时序图，增加了源码定位链接。18 项独立测试均重新运行通过。

[模块设计报告](A%20-%20战斗与卡牌.md)按职责、接口、规则与验证组织。类图说明各对象保存哪些数据，时序图展示双人操作的先后顺序。本文件按开发时间保留问题、当时的回复和后续修订。

## 边界情况推演

以下两组模拟问答由 Codex 根据已提交的代码和测试构造，未计入原始对话。

### 非法出牌是否会改变下一手牌

**问**　能量不足时，出牌失败，生命值、能量和手牌都没变。为什么还要继续打一轮？

**答**　牌堆界面按编号排序。假设错误处理把抽牌堆最上面的两张不同卡牌交换了位置，界面仍会显示同一份清单，下一手前两张牌的顺序却会对调，同一个手牌下标可能选中另一张牌。

**追问**　怎样排除洗牌造成的差异？如果起手没有高费牌怎么办？

**答**　[rejected_actions_test.cpp](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/rejected_actions_test.cpp#L9) 用相同的种子和牌组创建两局，只在其中一局尝试非法操作。9 张牌里有 5 张需要 4 点能量，其他牌只有 4 张，因此起手 5 张至少包含一张打不出的牌。两局随后按同一顺序结束回合，再比较含有新手牌的快照。这样既能稳定触发拒绝分支，也能检查错误处理有没有影响下一次抽牌。

### 联机快照为什么允许缺两项，却拒绝只缺一项

**问**　客机收到的快照里，抽牌堆和弃牌堆的明细都缺失时能继续游戏，只缺弃牌堆明细时却会拒绝更新。空弃牌堆也会报错吗？

**答**　空牌堆仍有一条明细，内容为空，张数为 0。旧版主机对牌堆只发送张数，两条明细都缺失时，客机可以按旧格式读取，但不能据此还原卡牌编号。只收到一条时，数据不符合任何一种完整格式。

**追问**　如果解析到最后才发现明细缺失，前面读到的血量会不会已经显示在界面上？

**答**　[ApplySnapshot](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/Battle.cpp#L774) 先把数据读入临时对象。若快照携带牌堆明细，就检查[两条明细是否成对、张数是否相符](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/Battle.cpp#L821)。整条快照通过校验后，才替换当前战斗。[piles_test.cpp](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/piles_test.cpp#L32) 分别删除一条明细、重复插入明细、改变卡牌数量，检查错误快照被拒绝且原状态不变。若两条明细同时丢失，单凭这两个字段无法区分旧版消息和数据缺失。

## 验证范围

2026-12-27 在 Windows 上以 Release 配置重新构建并运行 `tests/battle`，18 项独立测试全部通过。联机相关用例在同一进程内检查主客机战斗对象之间的数据交换，未覆盖跨设备网络传输。
