# 构建与开发

## 1. 工具链

| 项 | 值 |
|---|---|
| 编译器 | **WinLibs MinGW-w64 GCC 16.2.0**，`x86_64-w64-mingw32`，POSIX 线程，**MSVCRT** 运行时 |
| 安装 | `winget install --id BrechtSanders.WinLibs.POSIX.MSVCRT --exact` |
| 路径 | `%LOCALAPPDATA%\Microsoft\WinGet\Packages\BrechtSanders.WinLibs.POSIX.MSVCRT_*\mingw64\bin` |
| 系统 | Windows 10/11 x64 |

**为什么用 MSVCRT 而不是 UCRT**：部分 Windows 镜像的 `System32` 缺少 `api-ms-win-crt-*.dll` 转发器（只有 `ucrtbase.dll`），UCRT 版编译出的程序启动即报缺 DLL。MSVCRT 版配合 `-static` 后，产物只依赖 `KERNEL32`/`msvcrt`。

## 2. 构建

```bash
bash scripts/build_release.sh
```

脚本做两件事：

| 产出 | 源文件 | 说明 |
|---|---|---|
| `dist/HumanLike_v0.2.exe` | 内核 + `params` + `engine_io` + `persona` + `util` + `main_engine` | 发布件，协议专用 |
| `build/humanlike_test.exe` | 上述 + `cli` + `accept` + `main_test` + `pipe` | 内部测试，不发布 |

关键编译参数：

```
-DNDEBUG -O2 -std=gnu++98 -fpermissive -static -static-libgcc -static-libstdc++
-finput-charset=GBK -fexec-charset=GBK -DHUMANLIKE_NO_UCCI
```

- `-finput-charset=GBK`：上游源码为 GBK 编码，不加会因中文注释报错
- `-DHUMANLIKE_NO_UCCI`：裁剪官方 UCCI 模块，去掉 `SHELL32` 依赖
- `-static*`：静态链接，保证零依赖

## 3. 源码结构

```
src/main_engine.cpp   发布入口
src/engine_io.cpp     协议前端（UCI/UCCI 自动识别、go/stop/线程）
src/params.h/.cpp     参数注册表（19 个）
src/persona.cpp       人格评估与采样
src/util.cpp          MoveStr/AppTime/SelfPath
src/accept.cpp        验收用例（内部）
src/cli.cpp           命令行对弈（内部）
src/main_test.cpp     测试程序入口
src/proxy.cpp         旧版继电器（内部保留，未参与发布）
src/uci_engine.cpp    旧版 UCI 前端（内部保留）
src/uci_stub.cpp      测试用 UCI 后端桩
vendor/eleeye-official/   官方 3.31 源码（含本项目补丁）
patches/                  补丁 diff
```

## 4. 回归

```bash
cd build
./humanlike_test.exe accept ../dist/HumanLike_v0.2.exe
```

门槛：25/25 通过，且 `perft 4 = 3290240`。

其它内部命令：

```bash
./humanlike_test.exe perft 4
./humanlike_test.exe selfplay 2 120
./humanlike_test.exe play --level 4      # 命令行对弈，便于人工观察
```

## 5. 常见构建问题

| 现象 | 原因 | 处理 |
|---|---|---|
| 中文注释处报错 / 行号错乱 | 源文件是 GBK | 保留 `-finput-charset=GBK`；不要把上游文件转成 UTF-8 |
| `undefined reference to StrStrIA` | 链接了 `parse.h`/`ucci.cpp` | 发布件需 `-DHUMANLIKE_NO_UCCI` 并排除该模块 |
| 启动即报缺少 `api-ms-win-crt-*` | 用了 UCRT 版工具链 | 换 MSVCRT 版 |
| 运行报缺少 `libstdc++-6.dll` | 没加 `-static-libstdc++` | 补齐 `-static -static-libgcc -static-libstdc++` |
| `UcciCommStruct does not name a type` | `search.h` 的守卫未生效 | 确认定义了 `HUMANLIKE_NO_UCCI` |

## 6. 发布流程

```bash
bash scripts/build_release.sh
cd build && ./humanlike_test.exe accept ../dist/HumanLike_v0.2.exe
cd .. && git tag v0.2 && git push origin v0.2
gh release create v0.2 dist/HumanLike_v0.2.exe --title "HumanLike v0.2" --notes-file docs/release-notes-v0.2.md
```

发布前检查：`objdump -p dist/HumanLike_v0.2.exe | grep "DLL Name"` 只应有 `KERNEL32`、`msvcrt`。
