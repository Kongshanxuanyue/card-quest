CardQuest 联机与平台（C 模块）README

项目简介

CardQuest 是程序设计范式 2026 期末项目选题三：Cocos2d-x 4.0 卡牌爬塔游戏，支持单机流程与局域网双人联机。每局 15 层，节点包括普通战斗、精英、首领、商店、事件、休息。联机时主机为席位 0，客户端为席位 1，主机权威结算，客户端发送操作并接收主机广播的状态。

本目录包含 C 模块（联机与平台，刘建韬）的程序文档、测试文档与本 README；C 模块代码位于 versions/integration-base/Classes/network，独立测试位于 versions/integration-base/tests/net。


开发环境与依赖版本

操作系统：Windows 10 或 Windows 11
编译工具链：Visual Studio 2022，安装“使用 C++ 的桌面开发”工作负载（MSVC v143）
构建系统：CMake 3.20 及以上（工程脚本最低要求 3.6，本机验证 4.4.4）
游戏引擎：Cocos2d-x 4.0，本机示例路径 G:/geren/fanshi/cocos2d-x-4.0
第三方库：cocos2d-x-3rd-party-libs-bin，按引擎 external/config.json 中的版本准备；Windows 侧使用引擎提供的 32 位预编译库，统一按 Win32 构建
语言标准：Windows 侧沿用引擎默认标准；Android 侧在 CMakeLists.txt 中显式设置 C++14；C 模块独立测试使用 C++14
系统依赖：Windows 使用 Winsock2，构建时链接 ws2_32，CMake 中定义 WIN32_LEAN_AND_MEAN 与 NOMINMAX
测试工具链：CMake 与 MinGW g++（本机为 WinLibs MinGW-w64 g++ 16.2.0）或 Visual Studio 均可构建 tests/net


引擎准备

下载 Cocos2d-x 4.0 源码，标签 cocos2d-x-4.0。
把 cocos2d-x-3rd-party-libs-bin 中对应版本的全部内容解压覆盖到引擎 external 目录，并把其中的 fbx-conv 移到引擎 tools 目录。
设置环境变量 COCOS2DX_ROOT 指向引擎根目录，例如 PowerShell 执行：
setx COCOS2DX_ROOT "G:\geren\fanshi\cocos2d-x-4.0"
也可以在 CMake 配置时用 -DCOCOS2DX_ROOT_PATH=引擎路径 指定，二者任选其一。


构建步骤

进入集成工作区目录 versions/integration-base，在仓库根目录执行：

cmake -S . -B build -G "Visual Studio 17 2022" -A Win32 -DCOCOS2DX_ROOT_PATH=G:\geren\fanshi\cocos2d-x-4.0
cmake --build build --config Release --target CardQuest -- -m:1 -p:CL_MPCount=1

说明：-m:1 -p:CL_MPCount=1 用于限制 MSBuild 和 cl 并行度，避免本机并行编译卡死，是验证过的稳定构建方式。Debug 构建把 Release 换成 Debug 即可。

构建产物位于 build/bin/CardQuest/Release：
CardQuest.exe 可执行程序
Resources 目录（构建时自动拷贝）
引擎 DLL（构建脚本自动拷贝到输出目录）

C 模块独立测试构建与运行：

cmake -S tests/net -B build/net-tests -G "MinGW Makefiles" -DCMAKE_CXX_COMPILER=g++ -DCMAKE_BUILD_TYPE=Release
cmake --build build/net-tests
cd build/net-tests
ctest --output-on-failure

预期 7 项测试全部通过：net.line_buffer、net.protocol、net.session、net.transport、net.discovery、net.room_sync、net.room_leave。
如果 Release 构建运行测试时出现启动崩溃，通常是 Git Bash 自带的旧版 libstdc++-6.dll 与实际编译器运行库不一致，把实际使用的 MinGW 或 WinLibs 的 bin 目录放到 PATH 最前面再运行即可。


启动方式

直接双击 build/bin/CardQuest/Release/CardQuest.exe，或在 Release 目录下执行 CardQuest.exe。
运行时需要同目录的 Resources 目录和全部 DLL；也可以通过环境变量 CARDQUEST_RESOURCES 指定资源目录。
分发给测试者时不能只发 exe，应把 build/bin/CardQuest/Release 整个目录打包为 zip，解压后双击 CardQuest.exe 即可，对方不需要安装 Cocos2d-x 或 VC++ 运行库。


操作说明

主菜单
主菜单提供开始单机冒险、联机对战、图鉴等入口；返回键在主菜单退出游戏。

单机流程
选择角色后进入冒险地图，在地图上选择可达节点，进入战斗或房间节点。
战斗中使用手牌，选择目标，结束回合；胜利后获得奖励牌与战利品。
地图包含普通战斗、精英、首领、商店、事件、休息六类节点；击败首领或战败后进入结算页。

联机大厅
主菜单进入联机对战进入大厅。
左侧显示局域网房间列表；右侧显示房间名与主机 IP 输入框。
创建房间：主机点击创建房间，输入或确认房间名后进入选角界面，等待客户端加入。
加入房间：客户端点击左侧发现的房间行，或在主机 IP 输入框输入主机地址后点击加入；支持输入 IP:端口 形式。
选角与准备：客户端选择角色后点击准备；主机选择角色并等待对手准备后点击开始章节。
连接状态：底部显示当前连接提示；掉线时显示正在重连、对手已掉线或主机已离开；右上角显示延迟毫秒数。
导出诊断：大厅点击导出诊断，把本机 IP、端口、连接状态与最近 80 条日志写入可写目录的 cardquest_diag.txt，状态栏显示导出路径。
返回大厅：主机离开或连接失败后，可点击返回大厅重新选择房间；点击返回主菜单会关闭连接并重置对局。

联机地图与选层
地图由主机广播，双方看到同一张 15 层地图。
双方各自点击可达节点进行推荐，推荐相同直接进入；推荐不同时用同一套种子规则随机选一个，两端进入同一个节点。
房间节点（商店、事件、休息）由双方各自打开、各自按自己的席位结算；战斗节点由主机开战，客户端等待主机进入战斗的通知。

联机战斗
客户端只发送出牌与结束回合操作，不能自行结算；主机权威结算并广播战斗快照。
双方各自使用自己的手牌、能量和遗物，敌人攻击会命中所有存活玩家，联机时敌人生命按人数放大，双人为 1.9 倍。
客户端等待同步超过 5 秒会提示等待同步，请检查连接，但不会改变战斗状态。

奖励与结算
普通或精英战斗胜利后，双方各自在奖励页选择一张牌，双方都选择后由主机推进到下一层。
商店、事件、休息结束后客户端会把自身席位状态同步给主机，主机合并后广播下一层地图；客户端在线时主机会一直等待 ROOM_STATE，只有客户端掉线后才按 4 秒兜底继续。
首领战或战败后双方进入结算页，主机每秒重发结算消息，客户端在战败或首领层 3 秒未收到结算消息时会按本地结果进入结算页。
结算页可返回主菜单重新开始，返回时关闭连接并重置对局。


联机准备步骤（选题三补充）

两台电脑接入同一个局域网（同一路由器或同一 Wi-Fi），确认处于同一网段。
首次运行 CardQuest.exe 时，Windows 防火墙提示时允许访问专用网络；也可以在 Windows 防火墙中手动放行 CardQuest.exe 的入站规则，并开放 TCP 9527、TCP 9528 与 UDP 9529。
主机启动游戏，主菜单进入联机对战，点击创建房间，确认房间名并选择角色，等待客户端加入。
客户端启动游戏，主菜单进入联机对战，等待左侧出现局域网房间后点击房间行加入；如果列表为空，在主机 IP 输入框手动输入主机 IPv4 地址后点击加入。
如果主机 9527 端口被占用，程序会自动尝试备用端口 9528，并把实际端口写入发现广播；客户端从列表加入会自动使用正确端口；手动输入 IP 未指定端口时会先试 9527，失败后自动再试 9528 一次。
客户端加入成功后选择角色并点击准备；主机看到对手已准备后点击开始章节，双方进入同一张地图。
联机过程中如果客户端掉线，客户端每秒自动重连，主机保留当前房间并等待重新接入；客户端断线超过 8 秒会显示主机已离开，可点击返回大厅重新加入。
联机排查：如果搜不到房间，先确认两台电脑在同一局域网、防火墙已放行、路由器未开启 AP 隔离；AP 隔离会挡住 UDP 广播，此时直接手动输入主机 IP 加入。需要排查时点击大厅的导出诊断，把生成的 cardquest_diag.txt 发给对方查看本机 IP、端口、连接状态与最近日志。


常见问题

搜不到局域网房间：检查两台电脑是否在同一网段、防火墙是否允许 CardQuest.exe、是否放行 UDP 9529；AP 隔离环境下改用手动输入主机 IP。
提示端口被占用：关闭占用 9527 和 9528 的程序；如果只占用 9527，程序会自动切换到 9528 并继续广播。
客户端连接失败：确认主机已创建房间、IP 地址正确、防火墙已放行；可以导出诊断文件查看连接状态与日志。
测试运行时崩溃：确认 PATH 中最前面的 MinGW 或 WinLibs 运行库与编译测试使用的 g++ 一致，或使用同一工具链重新构建。
CMake 配置失败：确认 COCOS2DX_ROOT 或 -DCOCOS2DX_ROOT_PATH 指向正确的 Cocos2d-x 4.0 目录，生成器使用 Visual Studio 17 2022 并指定 -A Win32。
