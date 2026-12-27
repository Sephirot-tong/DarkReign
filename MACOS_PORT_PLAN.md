# DarkReign 引擎 macOS 移植计划

基线为 [DragDay7/DarkReign 29aeab1](https://github.com/DragDay7/DarkReign/tree/29aeab1e6ff75588918465d9f12bfa06048b2453)。下文源码路径均相对上游根目录。

**当前进度** arm64 Release 版本已在 Apple M4 Pro 上使用英文 GOG v1.4 Hotfix 数据启动。构建、导入、运行和测试命令见 [README](README.md#macos-apple-silicon-experimental)。

### 本次资源验证

- 70 项 CTest、30 项 Python 项目测试和 13 项导入器测试全部通过。每关记录了 38–39 个模拟周期和 71–73 帧，启动测试日志中未发现 `No ML!` 或 `Missing game message`。
- GOG 构建 `55596739003951484` 安装清单中的 1,478 个文件均通过 MD5 校验。导入的 1,401 个文件逐一与源文件比对 SHA-256，全部一致。18 条音轨（02–10 和 12–20）均识别为 44.1 kHz 双声道 Vorbis。导入器也兼容 2015 年版的 02–11 音轨。
- 在项目根目录运行 `./artifacts/build-macos/dkreign-re`。需要记录启动阶段时，在命令前加 `DARKREIGN_NATIVE_TRACE_STARTUP=1`，日志存放在 `artifacts/build-macos/native-startup.log`。
- `campaign-startup` 测试使用独立配置和存档目录，检查两个主菜单、原版 29 张地图（含 4 个教程）及资料片 14 张地图。测试核对规则、任务标题、资料片简报和消息表，进入模拟后约 1.2 秒自动退出。测试跳过过场，使用 SDL 虚拟音频设备。完整通关、实际听感和跨平台联机仍需单独验证。
- 原版按需加载资料片消息。资料片标题兼容带前导零和不带前导零的键名。原版终关缺少 `SS_MISSION_NAME_13` 时使用原有进度标签 `SS_MISSION_PROGRESSION_16`。

### 关卡日志中仍有的异常

- 原版 M04F 和 M04I 中的两棵 `tree4` 无法放在 (54, 34) 和 (57, 34)。M04I 的 `GAMEMSG.TXT` 引用了 `GVINTC6.WAV`，而 `SOUNDS.FTG` 中的文件名为 `GVINTCL6.WAV`，该条语音可能缺失。
- 资料片 FGX7 的第 572、578、618 行使用 `SetSOrderTrail` 和 `Fire` 参数，解析器跳过了单位 1331、1333 和 1335 的三条路径指令。尚未验证对后续 AI 行为的影响。
- 单机关卡退出时网络模块记录 `Shutting Down when not initialised`，进程正常返回。

**首个里程碑是 Apple Silicon 上可从终端启动的 arm64 版本。** 复用 C++20、SDL2、POSIX 文件层和桌面 OpenGL 2.1。先验证窗口、单机、存读档，再做 Finder 启动和分发。Intel、Universal 2、原生 Metal 后端暂不列入首版验收。

## 本机验证

macOS 26.7.3，Apple Clang 21，Python 3.15.3，Homebrew 的 sdl2-compat 2.32.76、SDL2_mixer 2.8.2、CMake 4.5.1 和 Ninja 1.13.2。下表记录初次移植前的探测结果。

| 检查项 | 观察结果 | 对移植的影响 |
| --- | --- | --- |
| SDL Cocoa 隐藏窗口 | 桌面 GL 返回 `2.1 Metal - 90.5`，绿色像素回读为 0、255、0，GL 错误码为 0 | 可以验证上游桌面渲染器，仍需测试实际帧上传和滤镜 |
| 同一进程请求 GLES 2.0 | 创建窗口时报 `Could not initialize OpenGL / GLES library` | 本机不能直接沿用 Linux 默认路径 |
| `re-overlay-animation-tests` | 单独编译运行通过 | 可作为首批无资源测试 |
| `re-posix-path-tests` | 缺 `mkdtemp` 声明。补入 `<unistd.h>` 后有 3 处路径字符串比较失败 | 临时改为验证文件身份、已存在父目录和剩余路径后通过，原有写入、删除、越界和符号链接检查均保留 |
| ANet C 源码语法检查 | `hkeytab.c` 和 `dictset.c` 找不到 `<malloc.h>` | 先解决头文件，再验证完整链接和 UDP 行为 |

在本工作区复测图形环境只需 SDL2、pkg-config 和命令行开发工具，命令如下。

```sh
clang++ -std=c++20 -Wall -Wextra -Werror tools/macos_gl_probe.cpp \
  $(pkg-config --cflags --libs sdl2) -framework OpenGL -o /tmp/darkreign-macos-gl-probe
/tmp/darkreign-macos-gl-probe
```

退出码 0 表示桌面上下文创建和像素回读成功。GLES 结果只用于比较。驱动字符串中的 Metal 并不表示引擎已实现 Metal 渲染。

## 实施顺序与验收

### 1. 打通 Apple Clang 构建

- 使用 CMake 3.24+、Ninja、Python 3.11+、SDL2 和兼容该 ABI 的 SDL2_mixer。沿用 `tools/project.py deps` 准备锁定版本的 libsmacker。保留上游运行时数据生成和 zlib 预处理。
- 在 [CMakeLists.txt](https://github.com/DragDay7/DarkReign/blob/29aeab1/CMakeLists.txt) 的 UNIX 路径内增加 Apple 条件，保留 POSIX 和桌面目标，关闭 PortMaster。为桌面 GL 查找并链接 `OpenGL::GL`。让引擎和多人测试的编译器匹配覆盖 AppleClang，核对 `-ffp-contract=off` 和 `-fsigned-char`。
- 在 `src/re/third_party/anet/src/dp/` 的两个受影响文件中为 Darwin 使用标准分配声明。分别编译两个 UDP 驱动和静态库。仅对确有需要的第三方目标调整告警。
- **验收** 检查 `file` 和 `otool -L`，确认产物为 arm64、依赖可解析。无资源时程序应明确提示缺少数据并退出。运行路径、动画和无需原版数据的多人数学测试。

以下是已完成适配的构建和无资源测试流程，需在上游源码根目录运行。

```sh
python3 -B tools/project.py deps
cmake -S . -B artifacts/build-macos -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_OSX_ARCHITECTURES=arm64 -DDARKREIGN_PORTMASTER=OFF
cmake --build artifacts/build-macos --parallel
ctest --test-dir artifacts/build-macos -L macos-smoke --output-on-failure --no-tests=error
```

### 2. 让桌面渲染器支持 macOS

- 在 `src/re/platform/video_gl.{h,cpp}` 与 `video_gl_filters.{h,cpp}` 中分离渲染后端选择和操作系统判断。Windows 与 macOS 共享桌面 GL 2.1、GLSL 1.20 路径。Windows 独占 `GetSystemDirectoryW` 和 `opengl32.dll` 加载代码，macOS 由 SDL 创建上下文。保留 Linux GLES。
- 同步调整 [render/video.cpp](https://github.com/DragDay7/DarkReign/blob/29aeab1/src/re/render/video.cpp#L554) 的 `use_gpu_indexed_locked`。桌面路径先将调色板索引转换成 RGBA，再上传纹理。避免调到仅 GLES 实现的 `DrawIndexed`。现有桌面代码使用 `glBegin`，需保持兼容上下文。
- 将 Mesa 离屏 GLES 测试限定在适用平台。移植 `re_gl_present_tests.cpp` 的像素回读部分，隔离 WGL 专有检查，在登录桌面会话运行。
- **验收** 验证四角颜色、画面方向、调色板更新、黑边、最近邻与线性采样，逐项验证 2xSaI、2xBRZ、HQ4x。在 Retina 缩放、调整窗口和全屏切换后复查鼠标落点。

### 3. 接入用户数据，完成单机闭环

- 按[上游说明](https://github.com/DragDay7/DarkReign/blob/29aeab1/README.md)使用用户自备的英文 GOG v1.4 安装目录。使用 `ports/portmaster/stage_gog.py` 向新建的私有 `gamedata/` 导入。原安装保持只读，游戏数据及派生表不加入源码或分发包。
- 先从构建目录运行，验证 `src/re/core/dk_standalone_main.cpp` 的相对路径约定。为 `tests/re_posix_path_tests.cpp` 显式包含 `<unistd.h>`，区分现有文件和待创建文件的路径检查。在大小写敏感与不敏感卷上分别回归。
- **验收** 主菜单、过场动画、音效、音乐、战役和遭遇战可用。验证选择、移动、建造、暂停、保存、退出、重启读档和设置持久化。检查地图编辑器另存场景。导入后运行完整 CTest，单列需要资源或图形会话的测试结果。

### 4. 封装应用和验证联机

- 通过 CMake 生成 `.app`，采用 `~/Library/Application Support/DarkReign/` 存放私有数据、配置和存档。统一处理音频根目录、原版数据定位和编辑器场景写入，消除 Finder 启动对当前目录的依赖。首次缺数据时给出导入入口。
- 打包动态库并检查相对加载路径。在无 Homebrew 的干净用户环境复测。公开分发前准备签名、公证、许可证、对应源码及第三方声明。
- 按[上游多人验证文档](https://github.com/DragDay7/DarkReign/blob/29aeab1/docs/multiplayer-verification.md)使用同版本、同数据的 Windows 或 Linux 对端比对回放，再测局域网发现和手动 IP。联机结果独立记录。
- **验收** Finder 双击启动、更新后保留配置与存档、分发包不含商业数据。只有跨平台验证通过后才标记联机受支持。
