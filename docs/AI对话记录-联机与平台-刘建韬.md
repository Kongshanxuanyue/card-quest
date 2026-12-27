AI 对话记录 联机与平台（C 模块）

说明：以下为本人与 AI 协作过程的整理稿，按主题归纳，不是逐字聊天记录。涉及代码写作的轮次均要求 AI 把代码逻辑、算法、模块交互和边界情况讲清楚，本人已结合代码逐段核对、理解并验证。

第一轮 联机模块总体方案

我：请先给出方案，不写代码。C 模块负责联机与平台，需要支持局域网双人整章联机、断线重连和房间发现，请给出总体设计、主要对象职责、关键交互和异常状态处理。

AI：建议按层拆分。底层用 NetHost 和 NetClient 负责 TCP 连接与收发，LineBuffer 负责把字节流按换行切成消息并按线程安全入队；Protocol 集中维护消息表和格式校验；NetSession 作为进程内单例会封装主机/客户端身份、心跳、延迟、重连状态和最近一次状态补发；Discovery 负责 UDP 9529 房间广播与浏览；BattleNet、MapNet、RewardNet 三个适配层按阶段消费消息，避免场景切换时吞掉其他阶段的消息；LobbyScene 负责大厅，NetStatusOverlay 负责显示重连和延迟。

整章联机采用主机权威：主机固定为席位 0，客户端为席位 1，战斗、奖励和楼层推进由主机结算，客户端只发送操作和接收主机广播的状态。地图由主机广播 MAP，双方各自推荐节点，推荐相同直接进入，不同时用 seed 加 floor 做确定性随机，保证两端进入同一节点。商店、事件、休息由双方各自按席位结算，客户端离店后发送 ROOM\_STATE，主机合并后广播下一层 MAP。

断线方面：双方每 2 秒发 PING，6 秒内没有收到任何数据判对端掉线；客户端断线后每秒重连，超过 8 秒判主机已离开；主机接受新连接后补发最近一次 SendState 的内容。房间发现用 UDP 9529 广播 CARDQUEST\_ROOM 消息，客户端维护 3 秒 TTL 的房间表并按 IP 加端口去重。

主要边界：消息过长或格式非法直接丢弃；空行丢弃；主机端口被占用时尝试备用端口 9528 并把实际端口写入广播；广播失败时静默降级，允许手动输入 IP；任何等待都要有超时或错误状态，不能让界面永久卡住。

第二轮 独立模块测试方案

我：根据 C 的各项功能规划单独的模块测试，先给出方案，不写测试代码。需要说明拆哪些测试、覆盖哪些代表性规则和边界情况，以及怎样脱离 Cocos2d-x 界面运行。

AI：建议拆成 6 个独立控制台测试，统一使用 C++14 和简单的 CHECK 宏，失败时打印文件名、行号和判断条件。

line\_buffer\_test：覆盖 SplitString 保留空字段、NowMillis 单调、空队列、多行 Push、Peek 不消费、分片到达、空行丢弃、TakeIf 只匹配队首前缀、SetFilter 消费 PING/PONG、64KB 无换行丢弃、空指针参数、多线程 Push。

protocol\_test：覆盖消息表完整性、协议 Markdown 生成内容、WriteProtocolMarkdown 幂等、ValidateMessage 对合法、非法、越界、超长消息的判断。

session\_test：覆盖端口常量 9527 和 9528、初始状态、日志时间戳格式与 80 条截断、StartHost 进入等待、Close 复位、Join 异步连接状态。

transport\_test：覆盖端口占用检测、回环连接与消息收发、非法消息丢弃、PING/PONG 在接收线程内部消费、连接死端口时的后台重试。

discovery\_test：覆盖本机 IPv4、无广播时房间列表为空、广播字段匹配、TTL 过期后房间消失。

room\_sync\_test：覆盖联机开局、ROOM\_STATE 序列化与校验、ApplyPlayerState 合并与非法状态回滚、商店消费后的铜钱回归、MAP 恢复双方真实余额。

room\_sync\_test 不直接编译依赖 Cocos2d-x 文件系统的 Content.cpp，而是提供一个轻量内容桩，只实现 Run 和 EnemyCatalog 需要的角色、卡牌和遗物查询，保证测试可以独立运行。

边界和注意事项：测试用端口要动态分配，避免和本机服务冲突；业务测试消息必须是 ValidateMessage 认可的格式，否则会被接收线程过滤；Windows 下要链接 ws2\_32；Release 运行测试时要保证 MinGW 运行库 PATH 与编译工具链一致。

第三轮 项目文档与 README 方案

我：需要写 C 的项目文档和 README，先给出方案，不直接写内容。文档除基础内容外还要包含整章联机、断线重连、房间发现三个功能的额外说明；对有代表性的规则和边界情况提供可运行单元测试或展示资源管理与异常处理；提供可复现的构建流程和真实提交记录；说明至少 6 项 C++ 特性的使用场景、为什么用和解决什么问题；说明主要对象职责、关键交互和规则状态，可以配类图、时序图或少量代码引用；另外 README 要写明开发环境、依赖版本、构建步骤、启动方式和操作说明，并补充选题三的联机准备步骤；还要给 C 的代码补充合理注释。README 和文档暂时放到独立文件夹，主文档在原基础上更新。文档不要使用多余的 Markdown 装饰格式。

AI：文档建议按以下结构组织：项目与 C 模块职责、需求分析、总体设计、主要对象职责与关键交互、详细设计、三大功能专题、协议规范、测试与资源管理、C++ 特性说明、构建与复现流程、分工与提交记录、已知限制。类图使用 NetSession、NetHost、NetClient、LineBuffer、Protocol、Discovery、三个适配层、LobbyScene 和 NetStatusOverlay；时序图覆盖大厅开局、整章联机、房间结算、断线重连和房间发现；状态部分说明 LinkState 六态以及心跳、重连、房间等待规则。

C++ 特性建议写 8 项：STL 容器、迭代器与 STL 算法、类继承与多态、智能指针与 RAII、Lambda 与 std::function、枚举类与 constexpr、多线程与同步、现代 C++ 语法与统一错误处理策略。每一项都对应到实际文件，例如 LineBuffer 的 std::queue、NetSession 的 std::deque 日志、Discovery 的 remove\_if 加 erase、NetSession 的 unique\_ptr pimpl、NetSession::LinkState、NetHost 和 NetClient 的 thread、mutex、atomic。

README 按开发环境与依赖版本、引擎准备、构建步骤、测试构建、启动方式、操作说明、联机准备步骤、常见问题组织。联机准备步骤要写清两台电脑同一局域网、防火墙放行 TCP 9527 和 9528 以及 UDP 9529、主机建房、客户端从列表选择或手动输入 IP 和端口、备用端口回退、导出诊断 cardquest\_diag.txt 的排查方法。

代码注释方面：在 C 自有文件顶部补主责和职责说明，在关键逻辑处补“为什么”和边界说明，例如接收线程与锁的归属、socket 生命周期、心跳消费、重连状态转换、端口回退、日志截断、协议校验、TTL 去重、适配层无处理器时不消费 RESULT；不改业务逻辑，只补注释。

第四轮 双开实测问题研究

我：这是双开实测记录：房主先离开雾市，客机延迟约 12 秒离开，客机买到的烈性催化没有保留，第四层和第五层两端铜钱显示不一致，第六层双方都显示客机 75 铜钱、10 张牌。研究原因，不要直接修改代码。

AI：根据日志时间线，房主 20:08:04 离开，20:08:05.682 回到第四层地图；客机直到 20:08:18.077 才离开。房主离店后 MapSceneNet 的 OnRoomClosed 立刻把 waiting\_room\_state\_ 置为 true 并开始累计 room\_wait\_，4 秒左右没有收到 ROOM\_STATE 就触发超时，广播了房主当时的状态：客机仍是 60 铜钱，牌组仍是主机的 10 张。

客机离店时先发送自己的 ROOM\_STATE（5 铜钱、11 张牌），然后地图恢复 update，消费队列里早先收到的旧 MAP。Run::ApplyMap 会用旧 MAP 的铜钱覆盖本地铜钱，若同局保留条件不成立还会按角色初始配置重建牌组，所以客机本地被改回 60 铜钱。主机收到迟到的 ROOM\_STATE 后调用 ApplyPlayerState，把主机侧客机改成 5 铜钱、11 张牌，但因为 waiting\_room\_state\_ 已经是 false，第 62 行的重新广播分支不成立，主机不会把合并结果发回客机。

更关键的是 room\_state\_ready\_ 在非等待状态下被置成 true 后没有清理。第四层休息时主机离店，OnRoomClosed 检查到这个残留标志，立刻用主机当时的旧状态广播 MAP，造成第五层两端铜钱再次互换：主机看到客机 60 铜钱，客机看到自己 5 铜钱。

第五层战斗和奖励以主机为准。主机 Run 里客机牌组一直是 10 张，客户端战斗用的是主机 STATE 快照，所以战斗中也是 10 张且没有烈性催化；奖励时客户端 ApplyReward 又用主机 REWARD 行里的牌组覆盖客户端牌组。同时 ApplyReward 第 659 行仍按层数重算铜钱，30 + (4 + 1) × 15 = 105，所以奖励页显示余额 105；最后下一张 MAP 又把双方覆盖成主机结算后的 75 铜钱、10 张牌。期望值是 60 − 55 + 15 = 20 铜钱、11 张牌。

我：为什么会出现这种超时的问题呢？

AI：直接原因不是网络延迟，而是主客离店时间不同步。商店、事件、休息是双方各自独立打开的，没有“双方都离开才一起推进”的握手。主机自己离店时就开始 4 秒计时，而客机只有在点击离开房间、进入 RoomScene::ReturnToMap 回调时才发送 ROOM\_STATE。客机在房间里看牌、犹豫的时间不发送任何消息，主机到点就必然超时。日志里主机超时约在 20:08:09，客机 20:08:18 才离开，超时发生时客机的 ROOM\_STATE 还没有产生，不是消息发慢了。并且事件和休息也走同一条 OnRoomClosed 路径，同样会出现这个问题。

第五轮 整合与离开节点逻辑修改

我：请你把相关内容逻辑和算法细致讲清：先下载现有分支并整合，再按方案修改离开某节点的逻辑（不只是商店，别的节点是不是也会出现这种问题）。

AI：先说明整合和其他节点的影响，再细致讲代码逻辑和算法。

一、分支整合

拉取远端后把三个模块分支合入 integration/base：A 的 origin/feat/base-battle b455a31，D 的 origin/feat/base-content-ui c56171a，B 的 origin/feat/base-run-map 2b2c3d2。合并后战斗测试增加到 16 项，D 新增了客机奖励余额测试，B 和 A 增加了文档与回归测试。

二、其他节点是否也有同样问题

商店、事件、休息都使用 RoomScene 派生页面，关闭时都走 RoomScene::ReturnToMap 到 MapSceneNet::OnRoomClosed，主机都在等待 ROOM\_STATE，所以三类房间节点都有同样的超时问题。本次修复放在公共的 MapSceneNet 路径，一处修改覆盖商店、事件、休息。

战斗、精英、首领、奖励、结算使用 BattleNet 和 RewardNet 的 STATE、REWARD、RESULT 流程，没有这个 4 秒房间等待；地图投票要求双方都推荐后才推进，也不属于这条路径。

三、MapSceneNet 离开房间逻辑的细致讲解

文件是 Classes/world/MapSceneNet.cpp。

原来的逻辑是：主机在 OnRoomClosed 里设置 waiting\_room\_state\_ = true、room\_wait\_ = 0；之后 update 里每帧 room\_wait\_ += delta，达到 4 秒就广播主机当前 MAP。收到 ROOM\_STATE 时先用 ApplyPlayerState 合并，再把 room\_state\_ready\_ 置 true，只有 waiting\_room\_state\_ 也为 true 才广播并清标志。问题在于超时后 waiting\_room\_state\_ 变成 false，迟到的 ROOM\_STATE 仍会把 room\_state\_ready\_ 置成 true 却不清掉，下一次 OnRoomClosed 就会立即广播旧状态。

修改后的算法分三步。

第一步，在主机 update 中循环调用 NetSession::TakeIf("ROOM\_STATE|", \&line) 取出所有房间状态。每条状态先调用 Run::ApplyPlayerState(line)；返回 false 说明格式或数值非法，直接跳过，不修改等待状态；返回 true 说明主机 Run 已合并该席位的铜钱、生命、最大生命、遗物和牌组，此时把 waiting\_room\_state\_ 置 false、room\_wait\_ 清零，并调用 network\_.BroadcastMap(Run::SerializeMap()) 广播合并后的地图。即使这条状态是在超时之后迟到的，也会重新广播正确的合并结果，客机最终会收到并收敛到同一状态。

第二步，如果处理完队列后 waiting\_room\_state\_ 仍为 true，先检查 NetSession::PeerOnline()。对手在线时说明客机可能还在房间里操作，直接把 room\_wait\_ 清零继续等待，不做 4 秒硬超时；只有对手掉线，才每帧累加 room\_wait\_，达到常量 kRoomStateTimeoutSeconds 即 4 秒后，把 waiting\_room\_state\_ 置 false、room\_wait\_ 清零，并用主机当前 Run 状态广播 MAP 作为兜底，防止客机异常时主机永久卡住。

第三步，最后继续调用 network\_.Poll()，保证 VOTE、MAP、BATTLE、RESULT 等原有消息照常处理。

OnRoomClosed 也简化了。客户端模式仍然在关闭房间时调用 Run::SerializePlayerState(1) 并 Send 给主机；主机模式只设置 waiting\_room\_state\_ = true 和 room\_wait\_ = 0，删除了原来检查 room\_state\_ready\_ 立即广播的分支，并删除了 room\_state\_ready\_ 成员。这样主客同时离店、主机先离店、客机先离店、迟到状态和重复状态都不会再触发旧状态广播。

边界情况说明：主机先离店、客机后离店时，主机在线等待，客机离店发 ROOM\_STATE 后主机合并广播；客机先离店、主机后离店时，客机的 ROOM\_STATE 已经排在主机的消息队列里，主机离店恢复地图 update 后会立刻取出、合并并广播；对手掉线时才走 4 秒兜底；非法状态被拒绝且不改变等待状态；重复状态会再次合并并广播，结果幂等。

与其他模块的交互：RoomScene、ShopScene、EventScene 负责在双方点击离开时调用回调；MapSceneBase::OnRoomClosed 进入 MapSceneNet 的虚函数；NetSession 提供消息队列、发送和 PeerOnline 状态；Run 提供 SerializePlayerState、ApplyPlayerState 和 SerializeMap；MapNet 负责把 MAP 通过 SendState 发给客户端，因此主机重连补发也会使用最新广播的 MAP。

四、Run 中 REWARD 铜钱逻辑的细致讲解

文件是 Classes/world/Run.cpp。

原来 ApplyReward 第 659 行使用 player.coins = kStartingCoins + (floor() + 1) \* kBattleCoins 按层数重算铜钱，这个公式只在没有商店、事件、精英额外收支时才是特例，所以会覆盖购买消费。修改后 SerializeReward 在原来 9 段后面追加主铜钱和客铜钱两段，变成 11 段，字段顺序保持不变，前 9 段的选牌、遗物、牌组和血量位置继续兼容旧解析。

ApplyReward 先判断 fields.size() == 11 得到 with\_coins，允许 9 段或 11 段，其他段数返回 false。单机模式下继续检查客席空字段，如果 with\_coins 还检查客铜钱字段为空。然后逐席位解析选牌、牌组和血量，并做候选牌池校验。with\_coins 为 true 时用 ParseNumber(fields\[9 + i], coins) 解析铜钱，要求非空、纯数字且大于等于 0，非法则整条返回 false；合法则直接采用主机结算后的 player.coins。旧 9 段格式没有铜钱字段时保留本地余额，不再按层数重算。校验和修改先在 players 副本上完成，全部通过后才一次性写回 impl\_->players，所以任何一条非法奖励消息都不会破坏当前状态。主机重发同一条 REWARD 时，客户端再次应用相同的铜钱、牌组和血量，结果幂等，不会重复加钱。

BattleFlow\.cpp 的 ClientReward 原来只接受 9 段，现在也允许 9 段或 11 段，原有字段下标 2、4、6 不变，只忽略末尾新增的铜钱字段。

五、测试与验证

在 tests/net/room\_sync\_test.cpp 增加了奖励行测试：SerializeReward 为 11 段且能通过 ValidateMessage；客户端 ApplyMap 到奖励前地图后 ApplyReward，铜钱应与主机结算值一致；重复 ApplyReward 铜钱不变；把铜钱字段改成 abc 时整条拒绝且不修改余额；再应用下一张 MAP 后楼层和铜钱保持正确。

验证结果：tests/battle 16 项全部通过；tests/net 6 项全部通过。修改的代码位置都在对应注释中标注了 C集成-11。

补充说明：代码注释补充和 tests/net 独立测试代码编写也属于 AI 辅助的代码部分，使用前均要求 AI 讲清对应函数的执行流程、与其他模块的交互和边界处理，本人已逐段核对并结合测试运行验证。
