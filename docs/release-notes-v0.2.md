# HumanLike v0.2

第一个公开版本：**纯协议、零依赖的单文件中国象棋拟人引擎**。

## 下载

- `HumanLike_v0.2.exe` — 386,458 字节，MD5 `d82e5220fe5d19c629ac09a5ef427b99`
- 仅依赖 Windows 系统库 `KERNEL32.dll`、`msvcrt.dll`

## 亮点

- **UCI / UCCI 自动识别**：棋软发 `uci` 走 UCI，发 `ucci` 走 UCCI；不需要命令行参数
- **19 个参数全部可由棋软设置**：棋风、段位、感知噪声、失误率、盲区、采样温度、时间倍率、哈希、开局库
- **拟人而非求强**：六种棋风 + 六维人格 + 感知噪声 + 只走"合理候选"的失误模型 + 候选采样
- **强度与人味解耦**：`Level`/`Depth` 控强度，`Temp`/`Noise`/`Blunder`/`Blindspot` 控人味

## 接入

| 棋软 | 设置 |
|---|---|
| Arena / CuteChess / Banksia（UCI） | 引擎选 exe，协议 UCI |
| 象棋巫师 / 兵河五四（UCCI） | 引擎选 exe，协议 UCCI |

参数说明见 [棋软使用说明](https://github.com/lasting0001/HumanLike/blob/main/%E6%A3%8B%E8%BD%AF%E4%BD%BF%E7%94%A8%E8%AF%B4%E6%98%8E.md)。

## 参数一览

`Persona` `Level` `Depth` `Temp` `Noise` `Blunder` `Blindspot`
`Aggression` `Solidity` `Exchange` `Risk` `Initiative` `Endgame`
`TimeMul` `Seed` `MultiPV` `Hash` `UseBook` `BookFile`

## 验收

25 项全部通过：perft 1–4 = 44 / 1920 / 79666 / 3290240；UCI/UCCI 双握手；19 个参数在两种语法下全部可设；MultiPV；`movetime` 生效；`stop` 15–20 ms 响应；自对弈合法。
详见 [docs/acceptance.md](https://github.com/lasting0001/HumanLike/blob/main/docs/acceptance.md)。

## 已知限制

- 未在真实 GUI 实机加载（协议层为自测）
- 不做后台思考（`ponderhit` 仅接受）
- `banmoves` / `probe` 接受但忽略
- UCCI 无 multiPV
- 未做真人段位标定与图灵测试
- 仅 x64

## 许可

引擎核心 LGPL-2.1（ElephantEye 3.31, Morning Yellow）。源码见 [仓库](https://github.com/lasting0001/HumanLike)，补丁见 `patches/`。
