# NOTICE

## ElephantEye（引擎核心）

本项目的引擎内核来自开源中国象棋引擎 **ElephantEye**：

- 上游：<https://github.com/xqbase/eleeye>
- 基线提交：`61c2f8b`（2026-10-24，`id version 3.31`）
- 作者：Morning Yellow（黄晨），Copyright (C) 2004-2012 www.xqbase.com
- 许可：**GNU Lesser General Public License v2.1**（见 [LICENSE](LICENSE)）

本项目对其做了有限修改（评估注入接口、无界面搜索 API、编译开关），完整改动见
[patches/eleeye-3.31-persona-hook.patch](patches/eleeye-3.31-persona-hook.patch)。
根据 LGPL-2.1，分发本项目的二进制时须同时提供对应源码，本仓库已包含全部源码与补丁。

### 例外声明

`eleeye/ucci.cpp` 与 `eleeye/ucci.h` 文件头声明：

> This part (ucci.h/ucci.cpp only) of codes is NOT published under LGPL, and can be used without restriction.

发布件 `HumanLike_v0.2.exe` **未链接**该模块（编译时定义 `HUMANLIKE_NO_UCCI`）。

## 本项目新增代码

`src/params.*`、`src/engine_io.cpp`、`src/persona.cpp`、`src/util.cpp`、`src/main_engine.cpp`
以及内部测试代码，均由本项目编写，同样以 LGPL-2.1 发布。

## 其他

- 仓库中不含任何第三方二进制依赖；发布件为使用 MinGW-w64 从本仓库源码自行编译。
- ElephantEye 名称与版权归原作者所有；本项目为非官方衍生作品。
