# 《雾钟塔》A 模块 AI 协作记录

**模块负责人** 宋品宣 · **开发工具** OpenAI Codex · **代码版本** [3d03416](https://github.com/Kongshanxuanyue/card-quest/commit/3d034169f8c391984a857668bf3899a876e1e5cc) · [战斗与卡牌模块设计](A%20-%20战斗与卡牌.md)

宋品宣提出玩法与联调问题，确定开发顺序。Codex 参与编写和调试战斗核心（`Battle`、`Player`、`Enemy`、`BattleDeck`）、场景与流程（`BattleScene`、`BattleFlow`）、联机快照读写（`Battle`、`BattleWire.h`），并编写和运行[战斗独立测试](https://github.com/Kongshanxuanyue/card-quest/tree/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle)。

## 开发对话节选

以下七组引文摘自项目开发会话，日期按北京时间记录。引文保留提问和回复的原文片段，省略部分上下文及链接。每组引文后的说明对应上列代码版本。文末另列两组模拟问答。

### 战斗与冒险如何交接角色数据

> **宋品宣**　2026-12-07
>
> 先做第一项，而且我觉得A和B其实区分不太开，我的内容很多也需要B的函数和类
>
> **Codex**
>
> 开战前，B 的 `Run::MakeSetups()` 把冒险里保存的血量、牌组和遗物整理成 `PlayerSetup`，再交给 A 的 `Battle::Setup()`。战斗中由 A 处理出牌、扣血和回合。打完后，再通过 B 的 `Run::SetHp()` 把剩余血量写回冒险，奖励和地图推进也走 `Run` 的接口。

[战斗入口](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/BattleScene.cpp#L59)读取冒险数据，[初始化函数](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/Battle.cpp#L376)为每个席位创建独立的战斗状态。角色在战斗中受到的伤害由战斗模块记录，战斗结束后再由[场景逐人写回生命值](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/BattleScene.cpp#L165)。

[setup_test.cpp](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/setup_test.cpp#L19) 在初始化后将传入角色的生命值改为 3，清空传入的牌组和遗物。战斗中的角色仍有 31 点生命、6 张牌和原有遗物。这验证了开战后修改输入数据不会改变场上的角色。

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

### 联机出牌由哪一端计算伤害

> **宋品宣**　2026-12-16
>
> 整合地图入口吧，双人联机同步是什么？你也可以做
>
> **Codex**
>
> 假设你是主机，杨同学是客户端。他打出一张攻击牌时，电脑会把出牌指令发给你，由你的电脑计算伤害，再把最新战况发送给他。这样双方看到的敌人血量就能保持一致。

[客机](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/BattleScene.cpp#L138)发送所选手牌的下标，等待主机确认。主机校验出牌条件、计算伤害，再将战斗状态发给客机。[snapshot_test.cpp](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/tests/battle/snapshot_test.cpp#L18) 用第二个战斗对象读取快照，验证它无法直接出牌或结束回合。收到截断的消息时，[快照读取函数](https://github.com/Kongshanxuanyue/card-quest/blob/3d034169f8c391984a857668bf3899a876e1e5cc/Classes/content/Battle.cpp#L774)拒绝更新，保留上一份有效状态。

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

## 边界情况推演（模拟问答）

以下问答由 Codex 根据已提交的代码和测试构造，仅用于分析边界条件，未计入开发对话。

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
