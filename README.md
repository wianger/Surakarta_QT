# Surakarta_QT

苏拉卡尔塔棋（Surakarta）的 Qt 实现，2024 年课程大作业 [panjd123/Surakarta](https://github.com/panjd123/Surakarta) 第 7 组。

包含三个程序：

| 程序 | 用途 | 用法 |
| --- | --- | --- |
| `Surakarta` | 带界面的客户端（Qt Quick，界面为英文）：本地对局、联机对局、回放上一局 | 直接运行 |
| `Server_Team_7` | 无界面的裁判服务端，按课程协议判走子、胜负和超时；下完一局、客户端都离开后自动退出 | `Server_Team_7 [端口]`，默认 10086 |
| `Client_Team_7` | 无界面的客户端，供课程自动测试：AI 下完一局后退出 | `Client_Team_7 ip 端口 [BLACK\|WHITE]` |

## 构建

需要 CMake 3.28 以上、Qt 6（Core、Network、Concurrent、Quick、QuickControls2，测试另需 Test、QuickTest）和支持 C++23 的编译器。CI 验证过的是 Linux 上的 Qt 6.13.0 和 Windows 上的 Qt 6.10.3，更早的版本没有验证。

```bash
cmake -B build -G Ninja -DCMAKE_PREFIX_PATH=<Qt 安装目录>/gcc_64
cmake --build build
ctest --test-dir build --output-on-failure
```

Windows 上把 `-DCMAKE_PREFIX_PATH` 指向 MSVC 版的 Qt，课程要求的 `Server_Team_7/`、`Client_Team_7/` 文件夹要自己建：把构建出的 `Server_Team_7.exe`、`Client_Team_7.exe` 分别放进去，再在各自文件夹里用 Qt 自带的 `windeployqt` 把依赖的 DLL 复制到 `.exe` 旁边（`Surakarta.exe` 也这样部署，要加 `--qmldir Surakarta`）。

## 运行

- 开局面板里选 “Local game” 或 “Online game”：
  - 本地：棋盘大小（6 到 26 的偶数；坐标用一个字母表示列，到 Z 为止）、每步秒数（从上一步的动画放完开始计）、不吃子步数上限，以及对手：另一位玩家，或 AI 执白 / 执黑（人机对战）；
  - 联机：服务端地址和端口、用户名（字母、数字、下划线）、颜色（`BLACK`、`WHITE` 或由服务端分配）、房间号（0 到 255）。联机固定用协议参数：6 路、每步 3 秒、40 步不吃子即结束（子多者胜，子数相同为和）。连不上、被拒或断线都会提示。
- 走子：先点自己的子，可走的位置会标出，再点其中一个。点到别处只会改选或取消，不会走出非法棋。棋盘随窗口缩放，标有协议坐标；我方颜色在下方（人机对战或联机执黑时棋盘倒转）。
- AI 托管（“AI play”）：轮到谁走都由 AI 代走：联机时就是你这一方，本地两人对局时是双方，人机对战时就是 AI 对 AI。本地每步思考 0.5 秒，联机 1 秒，在后台线程计算，界面不卡；托管时棋盘不接受点击。`Client_Team_7` 每步 90 毫秒，满足课程每步不超过 0.1 秒的要求。
- 结束后结算显示在对话框和消息栏里，并复制到剪贴板；“Play again” 再来一局。
- 回放（“Replay”）：对局之外才能用，读本机最近一局的行棋记录，用 “Back”“Next”（或左右方向键）一步步看，或拖动下方的滑条跳到任意一步。记录里没有棋盘大小：若本次运行下过的最后一局装得下记录里的坐标，就用它的大小，否则（例如重开程序后）取装得下这些坐标的最小偶数，至少 6，所以可能比原棋盘小。

程序在当前目录下写这些文件，每局覆盖行棋记录、追加日志：

- 行棋记录：`record/client/Team_7.txt`、`record/server/Team_7.txt`，格式如 `A1-B2 C2-D2 S#`。
- 网络日志：`log/client/Team_7.log`、`log/server/Team_7.log`，每行包括北京时间、第几步、收发、对方 IP、op 和三个数据段。

坐标按协议记：列用字母（A 起），行用数字，从黑方一侧数起，A1 是开局时黑方的角。

## 代码结构

| 部分 | 文件 | 说明 |
| --- | --- | --- |
| 核心库 `surakarta_core` | `surakartacore.*`、`surakartaagent.*` | 棋盘、规则、对局状态和 AI，只用标准库 |
| 网络库 `network` | `NetworkLibrary/` | 课程提供的网络库 |
| 协议 `protocol` | `surakartacommon.h`、`gamerecord.*`、`networklog.*`、`onlinesession.*` | 坐标与文字转换、行棋记录、网络日志、客户端一侧的协议（联机会话） |
| 界面 `surakarta_app` | `Surakarta/` | QML 模块 Surakarta：GameController 给 QML 提供棋盘、可走位置、计时、回放和消息；Main.qml、Board.qml、StartPanel.qml 是窗口、棋盘（绘制、坐标、选中和可走位置的标记、沿弧线的走子动画）和开局面板 |
| 服务端 `server_lib` | `surakartaserver.*`、`server_main.cpp` | 一个房间的裁判 |
| 命令行客户端 | `client_main.cpp` | 课程自动测试用的客户端：联机会话加 AI |

AI 是迭代加深的 alpha-beta 搜索，带静态搜索（只看吃子）和置换表，估值为子数，6 路及以下再加机动性，更大的棋盘再加双方可吃子的数目。搜索是选择性的：走法按置换表、吃子、杀手走法、历史得分排序，主变搜索，后序普通走法减深，并做空着裁剪；大于 6 路时，浅层只全搜吃子、躲吃和走后能吃子的走法，其余普通走法只试几步，这样大棋盘也能多搜几层。

## 测试与检查

`tests/` 下有六个 Qt Test 程序，`ctest` 一次运行：

- `tst_core`：规则、终局、坐标和 AI（6 路对随机对手；10 路和 26 路上吃白给的子、躲开被吃、守时）；
- `tst_server`：服务端协议，用脚本客户端经 TCP 测；
- `tst_session`：联机会话对真服务端：整局、再来一局、非法走子、认输、超时、被拒、连不上和断线；对假服务端：格式不对或多余的结束消息、我方走出终局后不再轮到我方、对手挪我方棋子不照走、重新连接时忘掉上一局的颜色；
- `tst_controller`：GameController：参数校验、点错不判负、走子动画的路线和时长、整局点击对弈、记录、结算、回放（视角、非法步、不受本地不吃子上限影响）、认输、超时、后台 AI（含思考中开新局），以及经真服务端的联机整局、被拒和断线；
- `tst_ui`：加载 QML 窗口（任何 QML 警告都算失败），点开局按钮、在棋盘上点击走子（含我方在下时的倒转棋盘）、开局面板选 AI 对手、各按钮在对局中、结束后和回放中是否可用、回放控件在最小窗口内、方向键和后退、连续前进时直接跳到、动画排队、结算框等动画放完再弹（点 Replay 或 Play again 时先弹，离开时作废）、结束时清掉选中、长提示换行、消息栏只在底部时跟随、坐标字在 26 路最小窗口下不重叠、开局面板不挡消息栏、窗口放大后棋盘跟着缩放；
- `tst_programs`：按课程测试脚本运行构建出的服务端和两个客户端，比对三份行棋记录。

代码格式用 `.clang-format`（clang-format 23），C++ 静态检查用 `.clang-tidy`（clang-tidy 23），QML 用 Qt 自带的 qmllint（`cmake --build build --target all_qmllint`）。GitHub Actions 在每次推送和拉取请求时于 Ubuntu 和 Windows 上构建并运行测试，在 Ubuntu 上做这三项检查（测试失败也照做），并在 Ubuntu 上用 AddressSanitizer 和 UndefinedBehaviorSanitizer 另编一份再跑全部测试（内存越界、释放后使用、泄漏和未定义行为都算失败）。
