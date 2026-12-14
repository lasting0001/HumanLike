# HumanLike

**一个"像人"的中国象棋引擎。** 零依赖单文件，只实现 UCI / UCCI 协议，可直接被任意棋类软件调用。

不追求最强，追求像人：会看走眼、会漏算、有棋风、有心情、思考时间像人。

[![Release](https://img.shields.io/badge/release-v0.2-blue)](https://github.com/lasting0001/HumanLike/releases)
[![License](https://img.shields.io/badge/license-LGPL--2.1-green)](LICENSE)
![Platform](https://img.shields.io/badge/platform-Windows%20x64-lightgrey)

---

## 它是什么

- **单文件、零依赖**：`HumanLike_v0.2.exe`（约 378 KB），只依赖系统 `KERNEL32`/`msvcrt`，不装运行库、不放 DLL、不带数据文件
- **协议自动识别**：棋软发 `uci` 走 UCI，发 `ucci` 走 UCCI，**不需要命令行参数**
- **19 个参数全部可由棋软设置**：棋风、段位、感知噪声、失误率、盲区、时间倍率、哈希、开局库……
- **基于 ElephantEye 3.31**（LGPL-2.1）二次开发：评估层可注入，搜索层增加根着法分数与协作中止

## 下载与接入

从 [Releases](https://github.com/lasting0001/HumanLike/releases/latest) 下载 `HumanLike_v0.2.exe`，然后：

| 棋软 | 设置 |
|---|---|
| **Arena / CuteChess / Banksia**（UCI） | 引擎选 `HumanLike_v0.2.exe`，协议选 **UCI** |
| **象棋巫师 / 兵河五四 / 鹏飞**（UCCI） | 引擎选 `HumanLike_v0.2.exe`，协议选 **UCCI** |

不需要填参数、不需要配路径。看到 `uciok` / `ucciok` 即加载成功。

## 参数速览

完整参数表（含默认值、含义、示例、FAQ）见 **[棋软使用说明](棋软使用说明.md)**。

| 参数 | 作用 | 默认 |
|---|---|---|
| `Persona` | 棋风：`steady` `fierce` `subtle` `exchange` `blitz` `grinder` | `steady` |
| `Level` | 段位 1–8（主旋钮：会重置噪声/失误/温度/盲区） | `5` |
| `Depth` | 搜索深度上限，0 = 按段位自动 | `0` |
| `Temp` | 采样温度，**0 = 严格最优**，>0 = 拟人随机 | `35` |
| `Noise` | 评估感知噪声（模拟看走眼） | `24` |
| `Blunder` | 每步失误概率 %（只在合理候选中选） | `14` |
| `Blindspot` | 盲区位掩码：1 牵制 / 2 底线炮 / 4 困马 / 8 车活动 | `2` |
| `Aggression` `Solidity` `Exchange` `Risk` `Initiative` `Endgame` | 棋风六维 0–100 | 见文档 |
| `TimeMul` | 思考时间倍率 % | `100` |
| `Seed` | 评估噪声种子 | `20261214` |
| `MultiPV` `Hash` `UseBook` `BookFile` | 候选数 / 置换表 MB / 开局库开关与路径 | `1` `20` `false` `-` |

UCI 写法：`setoption name Temp value 0`
UCCI 写法：`setoption Temp 0`

## 文档

| 文档 | 读者 | 内容 |
|---|---|---|
| **[棋软使用说明](棋软使用说明.md)** | 用户 | 接入方法、19 个参数全表、示例、常见问题 |
| [docs/architecture.md](docs/architecture.md) | 开发者 | 架构、注入点、搜索改造、参数注册表、协议前端 |
| [docs/build.md](docs/build.md) | 开发者 | 工具链、构建、回归、常见编译问题 |
| [docs/acceptance.md](docs/acceptance.md) | 开发者 | 25 项验收清单、证据、已知限制 |
| [docs/design.md](docs/design.md) | 开发者 | 拟人化改造设计（评估/采样/行为层） |
| [docs/research.md](docs/research.md) | 开发者 | 中国象棋拟人引擎技术路线调研 |

## 从源码构建

需要 MinGW-w64（**MSVCRT** 运行时，GCC 16.2 实测）：

```powershell
winget install --id BrechtSanders.WinLibs.POSIX.MSVCRT --exact
```

```bash
bash scripts/build_release.sh
cd build && ./humanlike_test.exe accept ../dist/HumanLike_v0.2.exe
```

产物：`dist/HumanLike_v0.2.exe`（发布件）、`build/humanlike_test.exe`（内部测试，不随包发布）。

## 设计取舍

- **强度与人味解耦**：强度由 `Depth`/`Level` 决定，人味由 `Temp`/`Noise`/`Blunder`/`Blindspot` 决定
- **不做后台思考**：`ponderhit` 接受但不预计算
- **不内置开局库**：默认关闭；需要时把 `BOOK.DAT` 指给 `BookFile`
- `Temp>0` 时 `bestmove` 可能不是第一条 PV —— 这是拟人采样，不是 bug

## 许可

引擎核心为 **LGPL-2.1**（ElephantEye 3.31，作者 Morning Yellow）；`ucci.cpp/h` 原作者声明不受 LGPL 限制，本发布件未链接该模块。人格层、参数注册表、协议前端为本项目新增代码，同样以 LGPL-2.1 发布。

详见 [LICENSE](LICENSE) 与 [NOTICE.md](NOTICE.md)。分发二进制需同时提供对应源码。
