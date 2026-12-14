# 架构与实现

> 面向开发者。用户接入与参数说明见 [../棋软使用说明.md](../棋软使用说明.md)。

## 1. 目标与边界

| 目标 | 做法 |
|---|---|
| 只做引擎 | 发布件只有一个行为：等握手 → 走协议。无 CLI、无分析器、无联网 |
| 零依赖 | 静态链接；不加载 DLL、不读数据文件；只依赖 `KERNEL32`/`msvcrt` |
| 参数全可设 | 一份注册表同时驱动 UCI 与 UCCI 的 option 声明与 setoption |
| 像人 | 评估加权 + 感知噪声 + 盲区 + 候选采样 + 失误模型 |

非目标：最强棋力、后台思考、开局库内置、多线程搜索（`threads` 是上游死参数，未实现）。

## 2. 目录结构

```
src/
  main_engine.cpp   发布入口：仅 --version 与协议
  engine_io.cpp     双协议前端：握手 / setoption / position / go / stop
  params.h/.cpp     19 个参数的注册表（声明 + 应用）
  persona.cpp       人格评估、候选采样、失误
  util.cpp          MoveStr / 时间 / 自身路径
  cli.cpp, accept.cpp, main_test.cpp, proxy.cpp, uci_engine.cpp, uci_stub.cpp
                    仅用于内部测试程序，不进入发布件
vendor/eleeye-official/
  eleeye/           引擎内核（官方 3.31 + 本项目补丁）
  base/             pipe / 汇编兼容层（发布件只用到极少部分）
patches/            对上游改动的完整 diff
scripts/build_release.sh
```

## 3. 总体结构

```
棋软 (GUI)
   │  UCI 或 UCCI（首行自动识别）
   ▼
engine_io.cpp ── params.cpp（注册表）── persona.cpp（评估/采样）
   │                                      │
   └────────► search.cpp SearchThink ◄────┘
                   │
       position / genmoves / preeval / evaluate / hash / book
                （ElephantEye 3.31 内核）
```

## 4. 对上游的改动（见 `patches/eleeye-3.31-persona-hook.patch`）

基线：`xqbase/eleeye` master `61c2f8b`（`id version 3.31`，2012 算法 + 2026 工具链）。

| 文件 | 改动 | 目的 |
|---|---|---|
| `search.h` | `SearchStruct` 增加 `int (__cdecl *Evaluate)(const PositionStruct*, int, int)`；新增 `ThinkResult`、`SearchThink()`、`SearchStop()`；`BuildPos`/`ucci.h` 加 `HUMANLIKE_NO_UCCI` 守卫 | 评估注入点、无界面搜索 API、可裁剪协议依赖 |
| `search.cpp` | `Evaluate()` 优先走注入指针；新增 `SearchThink()`；`Interrupt()` 在 headless 下恒 `false` | 同上 |
| `eleeye.cpp` | `main()` → `UcciMain()`；`evalapi` 加载/释放；选项注册 | 仅为上一版保留，发布件不链接此文件 |
| `ucci.h` / `ucci.cpp` | 新增 `UCCI_OPTION_EVALAPI` 解析 | 同上 |

> 发布件编译时定义 `HUMANLIKE_NO_UCCI`，因此不链接 `ucci.cpp`/`eleeye.cpp`/`pipe.cpp`，也去掉了 `parse.h` 引入的 `SHELL32::StrStrIA`。

## 5. SearchThink（根着法分数 + 预算）

上游只有单 PV，没有 MultiPV。`SearchThink` 用引擎自带 PVS 逐根着法做全窗口搜索，收集每个根着法的分数：

```cpp
int SearchThink(PositionStruct &pos, int nDepth, int nTimeMs,
                ThinkResult &res, int64_t llMaxNodes = 0);
```

- 迭代加深 1..nDepth，每层对全部合法根着法调用 `SearchPV`
- 时间/结点超限即中断；**未完成的一层整体丢弃**，沿用上一层分数（保证 `pv` 与 `bestmove` 一致）
- 返回 `res.wmv/wvl`（根着法及分数）、`res.mvBest`、`res.nDepth/nNodes/nTime`
- `SearchStop()` 置 `Search2.bStop`，用于 UCI/UCCI 的 `stop`

## 6. 人格评估（`persona.cpp`）

注入函数签名与 3.15 的 `EVALUATE.DLL` 兼容：`int Evaluate(const PositionStruct*, int alpha, int beta)`。

原生四项棋型各自乘系数（50%–150%，`Scale()` 夹紧）：

| 棋型 | 受哪个参数影响 |
|---|---|
| `AdvisorShape`（仕形/空头炮/沉底炮） | `Solidity`，并被 `Blindspot & 2` 削弱 |
| `StringHold`（车炮牵制） | `Aggression` 与 `Exchange`，被 `Blindspot & 1` 削弱 |
| `RookMobility`（车活动度） | `Initiative`，被 `Blindspot & 8` 削弱 |
| `KnightTrap`（受困马） | `Endgame`，被 `Blindspot & 4` 削弱 |

再加：

- 先行权 `PreEval.vlAdvanced` 按 `Initiative` 缩放
- 感知噪声：以局面 Zobrist 做确定性哈希，`σ = 0..60` 分（`Noise` 映射）
- **有噪声或盲区时关闭偷懒评价**（原 margin 160/80/40/20 会把噪声裁掉）

## 7. 候选采样（`SelectMove`）

```
候选集 = 分数 ≥ 最高分 - margin      margin = 60 - 6*Level + Risk/5 (≥20)
分数微调 = 吃子/将军加成（Aggression、Exchange）
采样     = softmax((score - max) / T)     T = 5 + 0.45*Temp
失误     = 以 Blunder% 在候选集内等概率另选一手
```

`Temp=0` 直接取最优。着法选择的随机种子混入：人格 `Seed`、局面 Zobrist、步数、以及**会话熵**（进程启动时间），因此跨局会有变化，但同一局内可复现。

## 8. 参数注册表（`params.cpp`）

```cpp
struct HlParam { name, type, default, min, max, defaultStr, combo, int*, special };
```

- 19 个参数只定义一次
- `HlParamsDeclareUci()` / `HlParamsDeclareUcci()` 生成两种协议的 option 行
- `HlParamSet(name, value)` 统一应用：`Persona`/`Level` 走特殊逻辑，其余写字段并 `PersonaInstall()`
- 语义：`Level` 会重置 `Noise/Blunder/Temp/Blindspot/Depth`；`Persona` 只写六维，不动 Level

## 9. 协议前端（`engine_io.cpp`）

- **自动识别**：读首行；`uci` → `g_bUci=true`，`ucci` → false；输出对应握手与 option 格式。连续 64 行都不是握手词则退出，避免挂死 GUI
- **命令**：`isready`、`ucinewgame/newgame`、`setoption`（两种语法）、`position`（startpos/fen + moves）、`go`（depth/movetime/nodes/wtime/time/infinite）、`stop`、`ponderhit`、`quit`
- **线程**：`go` 立即返回，搜索在工作线程；`stop` 调 `SearchStop()` 并 `WaitForSingleObject`
- **输出**：UCI 输出 `score cp|mate` 与 `multipv`；UCCI 只输出一条 `info`；`Temp>0` 时 UCI 至少输出 2 条候选，避免"bestmove 不在 PV 里"
- **开局库**：`UseBook` 且 `BookFile` 有效时，在搜索前用 `GetBookMoves` 按权重随机选招

## 10. 已知取舍

| 取舍 | 原因 |
|---|---|
| 不做后台思考 | 简化线程模型；`ponderhit` 仅接受 |
| `banmoves`/`probe` 忽略 | 上游实现依赖 UCCI 模块，发布件已裁剪；忽略不会崩 |
| UCCI 无 multiPV | 协议本身没有该字段 |
| 无开局库内置 | 零依赖约束；改为可选外部文件 |
| 单线程搜索 | 上游 SMP 未实现，未扩展 |
| 仅 x64 | 工具链与测试范围 |
