CardQuest 联机与平台（C 模块）测试文档

说明

本文档对应 C 模块（联机与平台，刘建韬）的独立模块测试，测试代码位于 versions/integration-base/tests/net，当前共 7 个测试目标，覆盖网络基础工具、协议、会话状态、主机与客户端传输、房间发现、房间状态同步以及房间离店等待专项回归。

测试使用 C++14 控制台程序，不依赖 Cocos2d-x 界面和资源，可独立编译运行。所有测试使用 TestCheck.h 中的 CHECK 宏，断言失败时输出源文件名、行号和判断表达式并以非零退出码结束。NetTestUtil.h 提供 FreeTcpPort、FreeUdpPort 和 WaitUntil 辅助函数，用于动态分配测试端口和等待异步网络状态。

测试环境与依赖

操作系统为 Windows 10 或 Windows 11。
构建工具为 CMake 3.20 及以上。
编译器为 MinGW-w64 g++，测试代码使用 C++14 标准。
Windows 网络测试链接 ws2_32，NetCommon.cpp 中的 NetInit 负责 WSAStartup。
联机传输测试使用本机回环地址和动态端口，不依赖外部网络。
测试不加载 Cocos2d-x，不读取真实 Resources 与 JSON 内容表。
room_sync_test 与 room_leave_test 使用 tests/net/content_test_catalog.cpp 作为轻量内容桩，提供 Run 和 EnemyCatalog 所需的角色、卡牌和遗物查询，避免引入 Content.cpp 对 Cocos2d-x JSON 头文件的依赖。

测试文件组成

TestCheck.h
提供 CHECK 宏，Release 构建下也会执行断言，失败时立即退出。

NetTestUtil.h
提供 FreeTcpPort 获取空闲 TCP 端口、FreeUdpPort 获取空闲 UDP 端口、WaitUntil 轮询等待条件成立，默认超时 3 秒。

content_test_catalog.cpp
测试专用内容桩，提供 warrior 与 poisoner 角色、初始牌组、遗物、卡牌查询和奖励卡池，不参与正式游戏构建。

CMakeLists.txt
定义 7 个测试可执行文件和对应的 CTest 用例名称。

line_buffer_test.cpp
对应测试名 net.line_buffer。

protocol_test.cpp
对应测试名 net.protocol。

session_test.cpp
对应测试名 net.session。

transport_test.cpp
对应测试名 net.transport。

discovery_test.cpp
对应测试名 net.discovery。

room_sync_test.cpp
对应测试名 net.room_sync。

room_leave_test.cpp
对应测试名 net.room_leave。

各测试覆盖内容

net.line_buffer

覆盖 SplitString 按分隔符拆分并保留末尾空字段、NowMillis 单调不倒退、空队列 Poll 返回 false、多行 Push 按换行分帧、Peek 不消费队首、分片到达后拼接完整、空行被丢弃、TakeIf 只匹配队首前缀且不匹配时保留队首、SetFilter 就地消费 PING 和 PONG、无换行数据超过 64KB 整段丢弃、line 指针为空时不崩溃、多线程同时 Push 与主线程 Poll 能收齐全部消息。

对应规则是按行分帧、队列线程安全、阶段消息前缀不能误消费、畸形超长数据直接丢弃。

net.protocol

覆盖 ProtocolMessages 非空且字段完整、包含 RESULT 与 CARDQUEST_ROOM、BuildProtocolMarkdown 包含标题、TCP 端口、UDP 端口和每条消息名称与格式、WriteProtocolMarkdown 首次写盘返回 true 且内容一致、第二次内容相同返回 false、ValidateMessage 对固定消息、CHAR、VOTE、PLAY、REWARD、载荷消息、RESULT 的合法与非法用例，以及 64KB 超长行拒绝。

对应规则是协议表与文档一致、消息格式严格校验、非法输入与边界值拒绝。

net.session

覆盖端口常量 9527 与备用端口 9528、初始状态与状态查询、LogEvent 写入与时间戳格式、超过 80 条后只保留最近 80 条、StartHost 使用空闲端口后进入 kWaiting 并写日志、Close 回到 kStopped 并写日志、Join 连接关闭端口时异步返回并进入 kConnecting 或 kHostGone、Close 后状态复位。

对应规则是会话状态机、诊断日志截断、主机启动与关闭、客户端异步连接。

net.transport

覆盖同一端口第二个 NetHost 启动失败且 LastBindPortInUse 为真、NetHost 与 NetClient 通过回环连接、CHAR 1 与 START 正常收发、非法消息 BAD_MESSAGE 被接收线程丢弃、PING 在接收线程内部消费且不进入业务队列、MAP|ok、END 与 STATE x 正常收发且队列无残留、连接关闭端口时 NetClient 后台重试次数大于等于 1 且不阻塞主线程。

对应规则是端口占用检测、按行收发、畸形消息过滤、心跳内部消费、异步连接与自动重试。

net.discovery

覆盖 GetLocalIPv4 返回非空且不含空格或制表符、RoomBrowser 启动后无广播时房间列表为空、RoomBroadcaster 广播房间名、TCP 端口、人数与上限且客户端能够收到、字段匹配、调用 Poll 超过 TTL 后房间列表过期清空。

对应规则是 UDP 房间发现、广播字段一致、TTL 过期清理。

net.room_sync

覆盖 Run::NewCoopGame 与 SetCharacter 建立双人联机局、初始铜钱为 30、SerializePlayerState(1) 以 ROOM_STATE|1| 开头并通过 ValidateMessage、ApplyPlayerState 更新席位 1 铜钱为 77 且保留牌组、遗物与生命、席位 0 不受影响、非法 ROOM_STATE 的席位越界、非数字、无效遗物、无效卡牌、字段不足全部返回 false 且不修改当前状态。

覆盖铜钱回归：席位 0 初始设置 20 铜钱，打完一场普通战斗后只增加 15，席位 0 为 35，席位 1 为 92，不能被旧公式覆盖成 45。

覆盖 SerializeMap 玩家段包含真实铜钱且通过 ValidateMessage，Reset 后 ApplyMap 能恢复联机状态、楼层 1、双方铜钱 35 与 92。

覆盖奖励同步：SerializeReward 包含主客铜钱字段、主机重发奖励保持幂等、ApplyReward 直接采用主机结算铜钱，非法铜钱字段整条奖励拒绝。

对应规则是房间按席位同步、非法状态回滚、战斗与奖励铜钱不被旧公式覆盖、MAP 铜钱恢复与旧格式兼容。

net.room_leave

覆盖 RoomLeaveWait 状态机初始不等待，Begin 后进入等待，客户端在线时即使经过 4 秒、12.4 秒也不触发超时，Finish 结束等待并清零，客户端掉线后累计满 4 秒才触发兜底，掉线期间重连会清零计时重新计算。

覆盖完整联机场景：主机与客机初始均为 60 铜钱，客机在商店购买后变为 5 铜钱、牌组增加一张；房主先离店并在线等待 12.4 秒，不广播旧 MAP；客机离店后主机 ApplyPlayerState 合并 ROOM_STATE，客机铜钱为 5、牌组保留 6 张；主机广播合并后的 MAP，客机应用后仍为 5 铜钱和 6 张牌，购买结果不丢失；客户端真正掉线时，掉线满 4 秒才允许兜底推进。

对应规则是商店、事件、休息统一使用同一套离店等待逻辑，客户端在线时等待 ROOM_STATE，只有掉线才 4 秒兜底，避免房主先离店、客机正常停留导致超时并广播旧状态。

代表性规则与边界情况汇总

分帧与队列边界：按换行拆行、保留空字段、空行丢弃、64KB 无换行丢弃、TakeIf 只匹配队首、SetFilter 消费心跳、多线程 Push 与 Poll，由 net.line_buffer 覆盖。

协议校验边界：固定消息白名单、CHAR 只允许 0 或 1、VOTE 与 PLAY 范围 0 到 99、REWARD 允许 -1 到 99、RESULT 必须三段且胜负为 0 或 1、载荷消息非空、64KB 超长拒绝，由 net.protocol 覆盖。

传输与端口边界：端口被占用时第二个主机启动失败并记录 port_in_use、非法消息丢弃、心跳内部消费、关闭端口异步重试，由 net.transport 覆盖。

房间发现边界：无广播时列表为空、广播字段匹配、TTL 过期清空，由 net.discovery 覆盖。

房间状态边界：非法 ROOM_STATE 全部拒绝且不修改状态、席位隔离、战斗铜钱只加一次、奖励铜钱采用主机权威值、MAP 恢复铜钱，由 net.room_sync 覆盖。

离店等待边界：在线不超时、延迟 12.4 秒仍等待、掉线 4 秒兜底、掉线重连清零、迟到状态合并后重新广播，由 net.room_leave 覆盖。

构建与运行

在 versions/integration-base 目录执行：

cmake -S tests/net -B build/net-tests -G "MinGW Makefiles" -DCMAKE_CXX_COMPILER=g++ -DCMAKE_BUILD_TYPE=Release
cmake --build build/net-tests
cd build/net-tests
ctest --output-on-failure

也可以直接使用 g++ 按 tests/net/CMakeLists.txt 中的源文件列表编译单个测试，例如 room_leave_test 需要链接 NetCommon.cpp、Run.cpp、EnemyCatalog.cpp、content_test_catalog.cpp，并链接 ws2_32。

如果 Release 测试运行时出现启动崩溃，通常是 Git Bash 自带的旧版 libstdc++-6.dll 与编译使用的 MinGW 或 WinLibs 运行库不一致，把实际使用的 MinGW 或 WinLibs 的 bin 目录放到 PATH 最前面再运行即可。

测试结果

2026 年 12 月 27 日在 integration/base 集成提交 1f472a2 上重新构建并运行。

tests/net 共 7 项全部通过：
net.line_buffer
net.protocol
net.session
net.transport
net.discovery
net.room_sync
net.room_leave

同一次集成还运行了 A 模块 tests/battle，共 18 项全部通过，用于确认本次合并 A 分支战斗更新与 C 模块房间、奖励修改后没有引入跨模块回归。

回归问题记录

双开实测日志“双开实测-雾市延迟离店”记录了以下现象：房主先离开商店，客机在商店停留约 12.4 秒后离开；旧逻辑在房主离开后固定 4 秒超时并广播旧 MAP，客机离店后又应用了队列中的旧 MAP，导致客机购买结果丢失，随后出现铜钱和牌组不一致。

该问题在提交 7798bbd 中修复：房间离店改为客户端在线时等待 ROOM_STATE，掉线才 4 秒兜底，收到 ROOM_STATE 合并后重新广播 MAP，移除残留 room_state_ready_，奖励铜钱改为主机权威同步。

提交 3aa0405 进一步抽出 RoomLeaveWait 状态机，并新增 tests/net/room_leave_test.cpp 专项回归测试，把在线不超时、掉线兜底、掉线重连清零、延迟离店合并和牌组保留固化为可重复执行的测试用例。

未覆盖范围与说明

LobbyScene、MapSceneNet、NetStatusOverlay 等 Cocos2d-x 场景类依赖引擎界面与资源，没有直接纳入独立单元测试，主要通过 RoomLeaveWait 状态机测试和双开实测覆盖。

真实 Content.cpp 依赖 Cocos2d-x 的 JSON 头文件和资源加载，独立测试使用 content_test_catalog.cpp 轻量桩，因此测试验证的是联机协议、状态机和 Run 的同步规则，不验证真实卡牌数值和界面布局。

协议 V2 握手尚未实现，测试只覆盖当前 V1 消息和新增 ROOM_STATE、REWARD 铜钱字段。
