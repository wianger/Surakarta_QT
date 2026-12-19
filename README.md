# Surakarta_QT

苏拉卡尔塔棋（Surakarta）的 Qt 实现，2024 年课程大作业 [panjd123/Surakarta](https://github.com/panjd123/Surakarta) 第 7 组。

包含三个程序：

| 程序 | 用途 | 用法 |
| --- | --- | --- |
| `Surakarta` | 带界面的客户端（界面为英文）：本地对局、联机对局、回放上一局 | 直接运行 |
| `Server_Team_7` | 无界面的裁判服务端，按课程协议判走子、胜负和超时 | `Server_Team_7 [端口]`，默认 10086 |
| `Client_Team_7` | 无界面的客户端，供课程自动测试：AI 下完一局后退出 | `Client_Team_7 ip 端口 [BLACK\|WHITE]` |

## 构建

需要 CMake 3.28 以上、Qt 6.5 以上（Core、Network、Widgets、Concurrent、Test）和支持 C++23 的编译器。

```bash
cmake -B build -G Ninja -DCMAKE_PREFIX_PATH=<Qt 安装目录>/gcc_64
cmake --build build
ctest --test-dir build --output-on-failure
```

Windows 上把 `-DCMAKE_PREFIX_PATH` 指向 MSVC 版的 Qt，构建后可用 Qt 自带的 `windeployqt` 把依赖的 DLL 复制到 `.exe` 旁边，得到课程要求的 `Server_Team_7/`、`Client_Team_7/` 文件夹。

## 运行

- 本地对局：选 “Local game”，设置棋盘大小（4 到 10 的偶数）、每步秒数和不吃子步数上限。
- 联机对局：选 “Online game”，填用户名（字母、数字、下划线）、颜色（`BLACK`、`WHITE` 或留空由服务端分配）、房间号（0 到 255）、端口和服务端地址。联机固定用协议参数：6 路、每步 3 秒、40 步不吃子判和。
- AI 托管（“AI play”）：本地每步思考 0.5 秒，联机 1 秒，在后台线程计算，界面不卡。`Client_Team_7` 每步 90 毫秒，满足课程每步不超过 0.1 秒的要求。
- 回放：用 “Next”“Back”“Jump” 或 “Play”，读的是本机最近一局的行棋记录。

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
| 界面 `surakarta_gui` | `mainwindow.*`、`surakartagame.*`、`surakartaboard.*`、`surakartapiece.*`、`choose.*`、`login.*`、`settings.*` | 窗口、棋盘绘制与动画、开局对话框 |
| 服务端 `server_lib` | `surakartaserver.*`、`server_main.cpp` | 一个房间的裁判 |
| 命令行客户端 | `client_main.cpp` | 课程自动测试用的客户端：联机会话加 AI |

AI 是迭代加深的 alpha-beta 搜索，带静态搜索（只看吃子）和置换表，估值为子数，6 路及以下再加机动性。

## 测试与检查

`tests/` 下有五个 Qt Test 程序，`ctest` 一次运行：

- `tst_core`：规则、终局、坐标和 AI；
- `tst_server`：服务端协议，用脚本客户端经 TCP 测；
- `tst_session`：联机会话对真服务端：整局、再来一局、认输、超时、被拒、连不上和断线；
- `tst_window`：界面，包括设置和登录校验、对局、记录、回放、结算和后台 AI；
- `tst_programs`：按课程测试脚本运行构建出的服务端和两个客户端，比对三份行棋记录。

代码格式用 `.clang-format`（clang-format 21），静态检查用 `.clang-tidy`（clang-tidy 21）。GitHub Actions 在每次推送时于 Ubuntu 和 Windows 上构建并运行测试，并做这两项检查。
