# 雾钟塔 CardQuest

程序设计范式 2026 期末项目，选题三。游戏采用 C++ 和 Cocos2d-x 4.0 开发，支持单人十五层冒险、单人八层快速模式和局域网双人合作。玩家选择守钟人或雾药师，在登塔过程中收集卡牌、搭配遗物，挑战塔顶的首领「镜子」。

[小组报告 PDF](./docs/雾钟塔小组项目报告.pdf) · [Word 版](./docs/雾钟塔小组项目报告.docx) · [Markdown 版](./docs/雾钟塔小组项目报告.md)

## 小组成员

|成员|分工|报告章节|
|---|---|---|
|A 宋品宣|战斗与卡牌。战斗核心、抽弃牌、效果和遗物结算、敌方行动、战斗界面与快照。|第三章|
|B 杨舸帆|冒险与地图。路线生成、敌人目录、房间交互、章节状态、战利品与推进。|第四章|
|C 刘建韬|联机与平台，同时负责集成。网络传输、协议、房间发现、大厅、同步、重连、诊断、分支合并及统一构建。|第五章、第七章|
|D 谢柯|内容与界面。卡牌与遗物定义、启动、选角、图鉴、奖励、结算、美术资源与内容验证。|第六章|

## 运行游戏

拿到 Windows 发布包后，完整解压 Release 目录，保留 CardQuest.exe、Resources 和同目录 DLL。双击 CardQuest.exe 进入主菜单。测试其他资源包时，可将环境变量 CARDQUEST_RESOURCES 设为对应的资源目录。

### 单人冒险

1. 点击「开始冒险」，切换职业并查看十张初始牌。每人初始有 50 生命和 30 铜钱。守钟人擅长留盾、易伤与连击，雾药师擅长叠毒、催化和回能。
2. 地图上用滚轮或拖动浏览路线。「定位当前层」回到当前位置。点击与上一落点相连的房间。单人切换快速模式会以当前角色从第一层重新开始。
3. 战斗中悬停查看卡面，点击手牌出牌，点击牌堆查看抽牌和弃牌情况。每轮基础能量为 3，基础抽牌数为 5。按「结束回合」交给敌人行动。
4. 普通战胜利获得 15 铜钱。精英战胜利获得 30 铜钱和一件可用的新遗物，遗物已集齐时额外获得 40 铜钱。三张候选中可选一张或跳过，跳过仍保留战利品。
5. 雾市提供购牌、遗物和删牌。事件按选项结算，休息可恢复生命。战胜塔顶首领或队伍全灭后进入结算页。

快速演示可走八层中路，依次进入普通战、事件、休息、精英、事件、商店、休息和首领。途中能演示六类节点、查看牌组、精英遗物、商店交易和最终结算。

### 局域网双人合作

两台电脑使用相同版本并连接同一局域网。允许 CardQuest.exe 在 Windows 专用网络通信。房间发现使用 UDP 9529，游戏连接使用 TCP 9527，备用端口为 TCP 9528。

1. 主机在「联机对战」输入房间名，创建房间并选择角色。主机为席位 0。
2. 客机点击房间行加入，或输入主机 IPv4 地址，也支持 IP:端口。手动加入未指定端口时先尝试 9527，再尝试 9528。127.0.0.1 用于同机双开。
3. 客机为席位 1，选角后点击「准备」。主机点击「开始章节」，两人进入同一张十五层地图。
4. 各自推荐可达节点。推荐相同立即进入，推荐不同则按种子与楼层从两票中决定。双方各自操作商店、事件和休息。主机先离开时等待在线客机提交本席状态。
5. 双人共享敌人，各自使用自己的牌、能量、护盾和遗物。敌人生命按基础值的 1.9 倍四舍五入。所有存活玩家都结束后敌人才行动，全体攻击由每人分别抵挡。
6. 客机发送出牌或结束请求，主机结算并同步战斗快照。双方选牌或跳过后统一推进。首领战或全队阵亡进入结果页，返回菜单会重置会话。

大厅可导出 cardquest_diag.txt，记录本机地址、端口、角色、连接状态和最近 80 条日志。联机中右上角显示延迟。客机断开后每秒尝试重连，重新接入时主机补发最近保存的状态。

## 从源码构建

仓库根目录包含 CMakeLists.txt、Classes、tests 等源码，报告和说明材料位于 docs 目录。下面的命令在仓库根目录执行。主程序使用 Visual Studio 的 Win32 构建，独立网络测试使用 MinGW，两种构建使用各自的输出目录。

|依赖|配置|
|---|---|
|系统与编译器|Windows 10 或 11，Visual Studio 2022，安装「使用 C++ 的桌面开发」和 MSVC v143|
|构建工具|CMake 3.20 及以上|
|引擎|Cocos2d-x 4.0，Windows 主程序使用配套的 32 位预编译库|
|平台库|Winsock2，链接 ws2_32，定义 WIN32_LEAN_AND_MEAN 和 NOMINMAX|
|独立测试|战斗与网络使用 C++14，冒险测试使用 GCC 14.1.0 和 C++17|

按引擎 external/config.json 指定的版本准备 cocos2d-x-3rd-party-libs-bin。将依赖解压到引擎 external 目录，把 fbx-conv 放在 tools 目录。下列 PowerShell 示例中的引擎路径需对应本机安装位置。

```powershell
$env:COCOS2DX_ROOT = 'G:\geren\fanshi\cocos2d-x-4.0'
cmake -S . -B build -G "Visual Studio 17 2022" -A Win32
cmake --build build --config Release --target CardQuest -- -m:1 -p:CL_MPCount=1
& .\build\bin\CardQuest\Release\CardQuest.exe
```

也可在 CMake 配置时通过 -DCOCOS2DX_ROOT_PATH 指定引擎根目录。构建脚本复制资源和 DLL。发布时打包整个 build/bin/CardQuest/Release 目录。

## 工程结构与数据流

|位置|用途|
|---|---|
|main.cpp、CMakeLists.txt|程序入口、统一编译和运行资源复制|
|Classes/content|战斗场景、战斗流程、内容配置读取|
|Classes/world|Run、地图、敌人目录、房间和章节推进|
|Classes/network|会话、主客传输、协议、房间发现和场景适配器|
|Classes/framework|共用控件、菜单、选角、图鉴及奖励结算|
|Resources/cards、Resources/ui|卡表、卡图、头像、遗物、背景、字体和许可|
|tests/battle、tests/net|独立战斗与网络测试|

启动后由 MenuScenes 进入选角和地图。Run 持有冒险进度，MakeSetups 为战斗准备玩家数据。Battle 处理回合与胜负，战后写回生命。Run 生成并缓存奖励，界面回传候选下标，TakeReward 统一推进。地图、战斗和奖励页分别使用 MapNet、BattleNet、RewardNet 接收本阶段消息。

## 测试结果与复现

小组测试已全部完成并通过。2026 年 12 月 27 日的集成提交 1f472a2 通过 18 项战斗测试和 7 项网络测试。

|范围|通过结果|
|---|---|
|战斗与卡牌|18 项，覆盖牌堆、效果、遗物、敌人意图、快照、日志、双人次序与确定性回放|
|冒险与地图|9 组，包括 1,000 个种子的地图生成、1,001 次地图往返及 2,942 个候选的可达性对照|
|联机与平台|7 项，覆盖分帧、协议、会话、传输、发现、席位同步及离店等待|
|内容与界面|20 种卡牌、8 件遗物、12 名敌人、100 个种子的双人章节模拟及奖励余额回放|
|整体验证|单人、快速登塔、局域网合作、奖励、房间交易、重连与结算全部通过|

### 战斗测试

```powershell
cmake -S tests/battle -B build/battle-tests -DCMAKE_BUILD_TYPE=Release
cmake --build build/battle-tests --config Release
ctest --test-dir build/battle-tests -C Release --output-on-failure
ctest --test-dir build/battle-tests -C Release -V -R battle.turn_order
```

双人次序用例中，两种结束顺序得到相同结果。敌人生命从 57 降至 53，中毒从 4 层降至 3 层，主客生命分别为 50 和 44。

### 网络测试

使用 MinGW-w64 的 g++ 和配套运行库，测试使用本机回环地址与动态端口。

```powershell
cmake -S tests/net -B build/net-tests -G "MinGW Makefiles" -DCMAKE_CXX_COMPILER=g++ -DCMAKE_BUILD_TYPE=Release
cmake --build build/net-tests
ctest --test-dir build/net-tests --output-on-failure
```

七个目标为 net.line_buffer、net.protocol、net.session、net.transport、net.discovery、net.room_sync 和 net.room_leave。离店专项中，客机从 60 铜钱花费 55 买牌，主机在线等待 12.4 秒。双方同步后客机保留 5 铜钱和 6 张牌。

### 地图与内容

在包含 BTest 的工程目录运行 BTest/RunTests.cmd。内容检查入口为 examples/card-quest/tests/ContentCheck.cpp。奖励回放中，客机战前为 60 铜钱，首次收奖、再次收奖和进入下一层均为 75 铜钱。

## 文档导航

- [战斗与卡牌](./docs/A%20-%20战斗与卡牌.md) · [战斗规则与验收](./docs/战斗规则与验收.md) · [战斗 AI 协作记录](./docs/A%20-%20AI%20协作记录.md)
- [冒险与地图及协作记录](./docs/B%20-%20冒险与地图.md) · [节点与场景协议设计](./docs/节点与场景协议.md)
- [联机与平台程序文档](./docs/程序文档-联机与平台-刘建韬.md) · [网络测试文档](./docs/C-联机与平台-测试文档-刘建韬.md) · [联机 AI 对话记录](./docs/AI对话记录-联机与平台-刘建韬.md)
- [内容与界面](./docs/内容与界面.md) · [资源和 AI 使用说明](./docs/D模块资源与AI使用说明.md)
- [接口契约](./docs/接口契约.md) · [联机对接清单](./docs/联机对接清单.md) · [集成改动记录](./docs/集成改动记录.md)

## 资源与许可

场景、角色、敌人、卡牌及遗物插画使用 ImageGen 生成，费用、文字和血条由程序绘制。思源黑体与思源宋体采用 SIL OFL 1.1，发布包保留 Resources/ui/fonts 下的 LICENSE-sans.txt 和 LICENSE-serif.txt。Cocos2d-x 引擎主体及 RapidJSON 使用 MIT 许可。各项来源和资源映射详见报告第六、九章。
