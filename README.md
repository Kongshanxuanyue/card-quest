# CardQuest 基础版骨架

## 目录

```text
Classes/
├─ content/
│  ├─ Types.h              A 公共枚举和 PlayerSetup
│  ├─ Content.h            D 卡牌、遗物、角色、敌人数据
│  ├─ ContentInternal.h    D 内部的卡面文字
│  └─ Battle.h             A 内部的战斗接口
├─ world/
│  ├─ Run.h                冒险流程的跨模块接口
│  └─ RunInternal.h        B 内部的 RunPlayer 和 kFloorCount
├─ network/
│  └─ NetSession.h         C 联机接口
└─ framework/
   ├─ SceneUtil.h          D 共享 UI 工具
   └─ SceneUtilInternal.h  D 内部的卡牌按钮和点击区域
docs/
└─ 接口契约.md             谁负责什么、哪些写死、哪些放开
```
共享头文件只有 5 个：`Types.h`、`Content.h`、`Run.h`、`NetSession.h`、`SceneUtil.h`。其余是模块内部头文件，谁写谁维护。
## 版本控制

### 分支
`main` 是保护分支，只接受 PR。四条开工分支：
- `feat/base-battle`：A，战斗与卡牌
- `feat/base-run-map`：B，冒险与地图
- `feat/base-net-lobby`：C，联机与平台
- `feat/base-content-ui`：D，内容与界面

不要直接在 `main` 上改，也不要在自己的分支里顺手改别人的模块。
### 同步 main
开始干活前、提 PR 前各同步一次：
```powershell
git switch main
git pull --ff-only
git switch feat/base-battle
git merge main
```
冲突在自己的分支里解决，不要把冲突带到 `main`。
### 提交
- 提交信息写清楚改了什么，推荐带范围：
```powershell
git add .gitignore .github Classes docs Resources README.md
```
### PR与冲突
- 目标分支都是 `main`，按 `.github/pull_request_template.md` 填写。
- 改到 5 个共享头文件、消息格式或文件归属，必须找对应负责人看。
- 只改自己模块内部，自己检查通过即可，但仍走 PR 合并。
- 不要对 `main` 强推，也不要在没通知的情况下强推自己的分支。
- 先 `git merge main`，再手动解决，不要整段覆盖别人的代码。
- 解决完重新构建、重新跑一遍自己的验收项。
## 代码写作

### 命名

- 类型、类、结构体用 `PascalCase`：`Battle`、`MapNode`、`NetSession`。
- 函数和方法用 `PascalCase`：`PlayCard`、`GetCard`、`SerializeMap`。
- 变量和参数用 `snake_case`：`player_index`、`hand_index`、`enemy_id`。
- 私有成员加尾部下划线：`players_`、`impl_`、`floor_`。
- 常量用 `k` 开头：`kFloorCount`、`kPort`、`kRelicUniversal`。
- 文件名和主类型一致：`Battle.h` / `Battle.cpp`。
### 头文件
- 一律用 `#pragma once`。
- 头文件只放声明和共享数据结构，不放实现；`Impl`、私有辅助函数放到 `.cpp`。
- 共享头文件只放“别人也要用”的东西。只有自己模块用的类型和函数，放 `*Internal.h`。
- 能前置声明就前置声明，不要为了一个指针 include 整个头文件。
- 头文件里不要写 `using namespace`。
- 包含顺序：自己的头文件、C++ 标准库、项目头文件。
### 实现
- 业务对象用 `std::unique_ptr` 管理，不手写 `new/delete`。
- 只读参数用 `const&`，只读返回值用 `const&`。
- 状态对象用 pimpl 隐藏内部成员，`Battle`、`Run`、`NetSession` 已经按这个方式写了声明。
- 函数失败返回 `false`，原因写进 `std::string* error`，不要抛异常。
- 不要在 UI 里直接改 `Battle` 或 `Run` 的私有状态；通过公开方法走。
- 联机时客户端只发指令，结算都在主机；不要把结算逻辑复制到客户端。
### 数据
- 卡牌、遗物、敌人的数值放数据表。
- 数据字段的“含义”不要改；数值可以自由调。
- 新增卡牌、遗物时检查 id 不冲突，联机两端用同一份表。
### UI
- 优先用 `SceneUtil.h` 里的工具函数，不要到处复制创建节点的代码。
- 控件用完就跟着场景释放，不要跨场景保存指针，也不要手动 `delete`。
- 颜色、间距、字号可以自由调，但不要改共享函数的签名。
### 注释
- 注释写“为什么”和“注意什么”。
- 公开接口的边界条件要写清楚：谁先调用、失败会怎样、指针周期。
- 中文注释可以，术语保持英文，比如 `player_index`、`STATE`、`SendState`。
- 改代码时顺手更新过期注释。


这份说明随骨架一起更新；接口细节以 `docs/接口契约.md` 和头文件为准。
