# 雾钟塔 · Windows 运行与验收

本目录是 D 模块的桌面入口。玩法、状态结算和类的分工见[内容与界面](../../docs/内容与界面.md)。素材、依赖和 AI 记录见[资源与 AI 使用说明](../../docs/D模块资源与AI使用说明.md)。

## 运行已有版本

将整个发行目录解压到本地，确保 `CardQuest.exe`、随包 DLL 和 `Resources` 位于同一目录，再启动游戏。若系统缺少 MSVC 运行库，需安装对应的 Microsoft Visual C++ x64 Redistributable。调试环境变量 `CARDQUEST_RESOURCES` 会覆盖游戏的资源搜索路径，验收发行包前应清除该变量。

画面按 960 × 640 设计，支持拖动边框及最大化，宽高比不同的屏幕可能留边。此入口由 [main.cpp](main.cpp) 初始化窗口、网络和场景提示。集成分支根目录有另一份入口，构建时请核对实际编译的文件。

## 从源码构建

本次验证使用 Windows x64、MSVC 19.52、Windows SDK 10.0.26100.0、CMake 4.3.2、Ninja 1.10.2 和 Git。

### Win64 SDK 配置

引擎和依赖在游戏仓库外单独维护。使用团队已适配的 SDK 时，将下方 `$engine` 指向包含 `cocos`、`cmake` 和 `external` 的根目录。自行搭建时，按以下版本准备源码、头文件和库。

| 组件 | 本次联调使用的版本 |
| --- | --- |
| [Cocos2d-x 4.0](https://github.com/cocos2d/cocos2d-x/tree/e3438ed3fd10a304b7ca2cd3dad9b29fead818d2) | `cocos2d-x-4.0`，提交 `e3438ed` |
| [官方外部依赖](https://github.com/cocos2d/cocos2d-x-3rd-party-libs-bin/tree/14040dbbcc14c12e5783c43003d9e5890c82de26) | `metal-support-22`，提交 `14040db` |
| [Win64 适配库](https://github.com/FlyingdutchmanC/Cocos2d-x_WIN64/tree/02dedaa4d986a548c729fa242c8a0ed44b367574) | x64 库及配套头文件，提交 `02dedaa` |

从上游源码构建时，需保留团队的 **Win64 补丁**。这些改动涉及窗口指针、Bullet 和 Chipmunk 接口、内置着色器的顶点颜色输入，以及 MSVC 并行编译和预编译头设置。在团队联调所用的 SDK 源码目录中运行 `git diff` 可查看具体改动。

本机 SDK 中的 **`libcharset.dll`** 来自 Anaconda 的 `Library/bin/charset.dll`，配置 SDK 时将其复制并重命名为 `external/win64-specific/icon/prebuilt/libcharset.dll`。[构建脚本](CMakeLists.txt)会把该文件及其他运行库复制到可执行文件所在目录。发布时保留 `libcharset.dll` 这个文件名，玩家无需安装 Anaconda。

### 编译与启动

打开已加载 MSVC **x64** 工具链的开发者 PowerShell，在游戏仓库根目录执行。将第一行替换为实际 SDK 路径。命令会编译工作区中的 D 代码，A、B、C 取自集成提交 `d0e537c`。缺少集成提交时先执行 `git fetch origin`。

```powershell
$engine = "D:/Dev/CardQuestSDK/cocos2d-x-4.0"
$config = "Release"
$build = "build/d-$config"
cmake -S examples/card-quest -B $build -G Ninja `
    "-DCOCOS2DX_ROOT_PATH=$engine" "-DCMAKE_BUILD_TYPE=$config" `
    "-DCMAKE_POLICY_VERSION_MINIMUM=3.5" "-DCARDQUEST_MODULE_REF=d0e537c"
if ($LASTEXITCODE -ne 0) { throw "配置失败" }
cmake --build $build --target CardQuest ContentCheck --parallel 6
if ($LASTEXITCODE -ne 0) { throw "编译失败" }
& "$build/game/$config/ContentCheck.exe"
if ($LASTEXITCODE -ne 0) { throw "内容检查失败" }
& "$build/game/$config/CardQuest.exe"
```

- 把 `$config` 改成 `"Debug"` 后重新执行，使用单独的构建目录。只做内容检查时，可只构建 `ContentCheck` 目标。修改卡表或图片后也要执行构建，让程序目录同步资源。
- 若使用已合并四人的完整源码，指定 `"-DCARDQUEST_MODULE_REF="` 即可读取本地 `Classes`。在 D 独立分支留空时，缺失的模块分别从 `origin/feat/base-battle`、`origin/feat/base-run-map`、`origin/feat/base-net-lobby` 解到构建目录。分支更新后楼层数可能变化，切换组合时另用一个构建目录。
- 已有提供 `cocos2d` 目标的上层工程仍可使用 `add_subdirectory(examples/card-quest)`。此时由上层工程提供 SDK 与运行库。

## 内容回归

[ContentCheck.cpp](tests/ContentCheck.cpp) 使用实际的战斗与冒险实现。不带参数时运行下表中的常规检查，通过后打印楼层数、房间类型数和 `PASS`，退出码为 0。客机奖励余额用下方的 `--client-coins` 单独检查。出现 `FAIL` 时先看对应项目和配置时打印的三个模块提交号。

| 检查 | 可复核的结果 |
| --- | --- |
| 卡表与资源 | 两名角色各 10 种牌，合计 20 种。检查实际出牌、效果文字、8 件遗物、12 种敌人、头像和字体。 |
| 护盾、催化与遗物 | 3 点护盾加腕绳触发撑钟架。压梁式保留一次余盾。镜子有 6 盾和 3 层毒时，催化令其损失 2 生命。 |
| 双人回合 | 滴毒与滴管施加 4 层毒。第一人结束时不扣血，重复结束被拒绝。两人都结束后进入第 2 回合，敌人扣 4 生命，剩 3 层毒。比较快照往返结果。 |
| 100 个地图种子 | 交换角色席位，沿可达节点推进。前 50 局双方选牌，后 50 局客机跳过。核对两副牌的内容、重复确认、余额、非战斗房间和首领结算。 |

同一组毒伤检查在十五层集成版中为 57 → 53，在独立战斗分支中为 30 → 26。测试以开战生命为基准，分别断言扣血、毒层和回合。地图检查直接调用冒险接口，未通过网络收发消息，也没有实打 100 次完整战斗。

## 12 月 26 日复测记录

### 战斗测试与常规内容检查

A 的 `b455a31` 新增三项测试。八回合对照验证查看牌堆不改变后续抽牌，非法操作测试检查拒绝后状态不变，双人测试交换结束次序并检查毒伤只结算一次。

| Release 战斗测试 | CTest 结果 | 双人回合测试中的敌人生命 |
| --- | --- | --- |
| A 独立分支 `b455a31` | 16/16 通过 | 30 → 26 |
| 集成版 `d0e537c` 保留五项原测试调整，合入 A 的新增测试 | 16/16 通过 | 57 → 53 |

战斗测试用固定数据，不经过网络。D 的常规 `ContentCheck` 使用游戏卡表，集成版 Debug 和 Release 均通过十五层、六类节点、100 个种子的检查。分支组合 A `b455a31`、B `5d9fe74`、C `d0e537c` 的 Release 也通过八层、两类节点、100 个种子的检查。

### 客机奖励余额回放

使用本次更新的测试程序，沿用上方构建步骤中的 `$build` 与 `$config`。单独运行以下命令，余额不符时退出码为 1。

```powershell
& "$build/game/$config/ContentCheck.exe" --client-coins
```

固定种子 `1`，房主守钟人，客机雾药师。每层选下标 0，双方都跳过选牌。十五层版前两层普通战，第三层进商店直接离开，第四层再打一场普通战。保存房主生成的地图和奖励消息，清空本局后按客机顺序回放，重复接收一次同一条奖励消息。

| 版本与结果 | 战前地图 | 首次奖励 | 重发奖励 | 下一层地图 |
| --- | --- | --- | --- | --- |
| 十五层版应有余额 | 60 | 75 | 75 | 75 |
| 十五层版 Debug、Release 均失败 | 60 | **90** | **90** | 75 |
| 八层版 Release 通过，前四层均为普通战 | 75 | 90 | 90 | 90 |

十五层版首次收到奖励时多显示 15 铜钱，重发没有再增加。集成提交 `d0e537c` 的 `Run::ApplyReward` 按层数推算余额，把商店也算作普通战。下一层 `ApplyMap` 读到房主发来的实际余额才恢复。D 的奖励页直接读取该余额。B、C 修复后应复跑此项，并在两台设备上核对奖励页与下一层地图。

## 12 月 25 日复测记录（D 版本 `bd07b39`）

| 依赖版本 | 配置 | 验证结果 |
| --- | --- | --- |
| 集成提交 `d0e537c` | Debug、Release | 两次均通过 `ContentCheck`。每次覆盖十五层、六类节点、100 个种子 |
| 战斗 `2f493ef`、地图 `5d9fe74`、联机 `d0e537c` | Release | 通过 `ContentCheck`。覆盖八层、两类节点、100 个种子 |

单人实测使用守钟人，切换到八层快速模式，种子为 `12345`。第一层走中路击败纸灯灵，点击「领取奖励」，先查看已有牌组，再返回选择「撞钟步」。返回地图后，牌组从 10 张增加到 11 张，「撞钟步」由 2 张增加到 3 张。胜利后余额为 45 铜钱，选牌前后没有变化。窗口最大化再还原后恢复到 960 × 640。

以上结果仅覆盖 D 模块的内容检查和上述单人流程。集成版的战斗测试通过 13 项，地图与冒险测试通过 5 项，另有 `FixedTowerTest`、`NodeResolutionTest`、`ShopTest`、`WalletTest` 四项失败，涉及楼层奖励和可选遗物的旧预期。

## 界面与双机验收步骤

1. 拖动边框、最大化再还原。切换两个角色，核对初始牌组、卡牌图鉴和遗物图鉴。打开地图并切换八层快速模式，确认重新开局。
2. 单人沿快速模式中路前进。普通战后查看已有牌组，返回选一张牌。到精英战检查这张牌是否保留，再核对遗物和铜钱。进雾市消费后记录余额，下一次结算应只累加实际收入。
3. 两台电脑解压同一个 Release 包，连接可互访的局域网。大厅发现用 UDP 9529，游戏连接用 TCP 9527，备用端口为 9528。房主创建房间，加入者从列表选择房间或填写房主的局域网 IPv4。只有同机双开使用 `127.0.0.1`。校园网隔离设备时，可改用允许设备互访的局域网复测。
4. 双方选角，客机准备，房主开始章节。推荐同一战斗节点，各出一张牌，先后结束回合，核对两端的敌人生命、回合数和状态提示。至少共同完成一场战斗。
5. 双方分别选牌，记录牌名和铜钱。进入下一房间后再查两端牌组和余额。有事件时记下双方看到的事件名称。发现差异时记录版本、种子、楼层及两端截图，交由对应模块排查。

在 `d0e537c` 的同机双开中曾观察到客机奖励牌丢失、事件不一致和选牌页临时余额偏差。以上三项需通过联机复测单独确认，不能依据内容检查通过就关闭。
