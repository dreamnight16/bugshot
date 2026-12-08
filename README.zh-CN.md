[English](README.md) · [简体中文](README.zh-CN.md) · [繁體中文](README.zh-Hant.md) · [日本語](README.ja.md)

---

# BugShot

[![CI](https://github.com/dreamnight16/bugshot/actions/workflows/ci.yml/badge.svg)](https://github.com/dreamnight16/bugshot/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)

**UI 问题取证工具。** 截取画面，标出位置，补充备注，导出报告。

## 工作流程

普通截图往往缺少坐标和上下文，复现问题时还要来回确认。BugShot 把截图、坐标、备注和 UI 元素信息放在同一份报告里。需要外部工具读取当前会话时，再启用可选的本地 MCP 服务。

## 功能特性

- **3 种截取模式** — 全屏（`Ctrl+Shift+P`）、区域（`Ctrl+Shift+R`）、窗口（`Ctrl+Shift+W`）
- **4 种标注工具** — 标注点、箭头、矩形框、自由画笔
- **撤销/重做** — 保留 50 步历史记录
- **缩放与平移** — 滚轮缩放，Shift+拖拽平移
- **MCP 服务器（Electron）** — 可选的本地 JSON-RPC + SSE 端点，供外部工具读取会话
- **导出格式** — Markdown 报告、标注截图 PNG、JSON 会话数据
- **UIA 集成** — 读取每个标注点对应的 Windows UI 元素名称、类型、类名和祖先树
- **多语言** — English、简体中文、繁體中文、日本語
- **系统托盘** — 放在托盘中继续运行
- **更新** — 从 GitHub Releases 检查新版本

以上为 Electron 版（v1.1.x）的功能，也是当前稳定发布版本。

## 原生 Qt 预览版

`qt/` 是 C++20 / Qt 6 的桌面重写，目前是可用但未完成的重构切片，不替代 Electron 稳定版。Electron 版继续作为稳定发布，Qt 版逐步完善原生捕获与编辑路径。

![Bugshot Qt 主界面](qt/docs/qt-dndl-1440.png)

*Release 构建，逻辑窗口 1440x900，显示缩放 125%，PNG 实际为 1800x1125。*

视图检查：[适应窗口](qt/docs/qt-view-fit-1440.png)、[100%](qt/docs/qt-view-100-1440.png)、[200%](qt/docs/qt-view-200-1440.png)、[100% 平移](qt/docs/qt-view-pan-1440.png)。四张都来自同一构建，均为 1800x1125。

会话资产库：[1440x900](qt/docs/qt-library-1440.png)、[980x640](qt/docs/qt-library-980.png)。两张都来自同一 Release 构建，列表中是此前通过界面 SAVE 存下的三个真实会话。

已实现：捕获光标所在显示器；在任意显示器上拖拽选区；从 WINDOW 菜单捕获可见的顶层窗口；箭头、矩形、自由画笔、编号标注点、不透明脱敏块；撤销/重做；保存会话、打开最近会话；导出 PNG + Markdown + JSON；读取前台窗口的 UIA 元素树并写入会话与 Markdown 报告；由 token 角色构建的 DNDL 3.0 界面；系统托盘菜单（显示/隐藏、捕获、区域、退出）；托盘可用时关闭窗口只隐藏；再次启动时恢复已有窗口；滚轮以指针为锚点在 10%–800% 内缩放；中键拖动或 Space+左键拖动平移；Ctrl+0 适应窗口，Ctrl+1 回到 100%，Ctrl+= / Ctrl+- 分级缩放；会话资产库（LIBRARY 或 Ctrl+L）列出已保存会话的捕获时间、图像尺寸和标注数，并可打开选中会话。

Qt 外壳按 DNDL 3.0 的对象链组织：选中的标注工具决定画布画什么，选中的标注对象驱动检查器的四个分区，命令、历史与会话组作用于同一份文档。62px 命令栏、84px 工具轨、画布和 320px 检查器是各自独立的对象面，不是通用仪表盘。逐区对象表在 `qt/README.md`。颜色、字体、间距和圆角在配置阶段从 `dreamnight-design/dist/qt/dndl_tokens.h` 读取；合成演示图保留字面像素，因为它代表被捕获的内容，而不是界面外观。画布把视图变换与文档分开，命中测试和绘制共用同一套图像到控件的坐标映射，导出读取文档像素。画布角标和页脚显示实时百分比以及 FIT/MANUAL。资产库页面读取的是会话条目而不是文档对象：选中行驱动右侧详情和打开/删除动作，BACK 返回同一画布。

Qt 版还会构建 `bugshot_mcp`：基于 stdin/stdout 的只读 MCP 服务，使用 JSON-RPC 2.0，不由 GUI 启动，也不监听端口。`list_sessions` 返回会话元数据，`read_session` 校验清单与图片路径并报告字节数和 SHA-256，`read_annotations` 返回注释。未知工具、绝对路径、包含 `..` 的路径、符号链接和 junction 都会被拒绝；stdout 只输出协议消息，stderr 只输出启动行。单条消息上限 1 MiB，请求串行处理。运行 `qt/build/bugshot_mcp.exe --sessions-dir <目录>`；省略参数时使用 Qt 版的会话目录。服务不提供截图、写入或导出工具。

Qt 版在 Windows 上创建系统托盘图标，菜单包含显示/隐藏、捕获、区域和退出。托盘可用时，关闭窗口只隐藏；退出会关闭窗口并结束进程。再次启动时，如果同一用户的本地实例名已经存在，新进程会向运行中的窗口发送 `show`，然后以退出码 0 结束。`--no-tray` 关闭托盘和单实例握手，关闭窗口即退出；`--screenshot` 同样不创建托盘。平台报告没有系统托盘时，关闭走普通退出路径。真实运行确认了 `WM_CLOSE` 后进程仍存活且窗口隐藏，以及第二次 `--demo` 启动退出码 0、原窗口恢复可见。仓库未附带托盘截图。真实运行中打开托盘菜单，通过 UI Automation 读取到显示/隐藏、捕获、区域和退出四项，并触发退出使进程结束；QtTest 覆盖菜单动作和关闭策略。真实鼠标点击菜单项未自动化。

会话资产库列出每用户会话目录下的一级子目录。每行显示来源、捕获时间、图像尺寸和标注数；空目录显示明确的空态。session.json 缺失、过大、无法解析、schema 版本不对、图片路径逃逸或图片头无法读取的目录会标为 CORRUPT，不能打开或删除。OPEN 把选中的清单与图片载入编辑器，并清空撤销历史。删除需要第二次确认，确认面板写明会话名并说明不可恢复；存储层拒绝根目录本身、根目录外路径、newer/../older 这类词法穿越、不是直接子目录的绝对路径，以及符号链接。方向键选择，Enter 打开，Delete 进入确认，Escape 取消或返回画布。--library 在启动后直接打开该页，用于截图检查。Qt 界面目前只有英文。

### 构建（Windows，MSYS2 UCRT64）

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,qt6-base}
export PATH="$MSYSTEM_PREFIX/bin:$PATH"
cmake -S qt -B qt/build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="$(cygpath -m "$MSYSTEM_PREFIX")" \
  -DBUGSHOT_DNDL_QT_DIR="$(cygpath -m "$PWD/../dreamnight-design/dist/qt")"
cmake --build qt/build --parallel
ctest --test-dir qt/build --output-on-failure
```

在已把 MSYS2 前缀加入 `PATH` 的 shell 中运行 `qt/scripts/package-windows.ps1`，可生成便携目录与 zip（含 Qt DLL、插件以及 MinGW/ICU 运行库闭包）。脚本输出 `qt/dist/Bugshot/` 与 `qt/dist/Bugshot-0.1.0-win64-portable.zip`。已验证的包含 118 个文件，解压后 85,912,346 字节，zip 为 34,456,843 字节。将包解压后仅保留 `C:\Windows\system32;C:\Windows` 的 `PATH` 启动，`--demo --screenshot` 退出码 0，生成 1800x1125 PNG（125% 缩放下 1440x900 逻辑尺寸）。

Qt 版还可用 `qt/installer/package-installer.ps1` 构建按用户安装的 Windows 安装包。脚本把便携文件与 Qt、MinGW、ICU、字体许可证一起暂存，再调用 NSIS 生成 `qt/dist/Bugshot-0.1.0-win64-setup.exe`；`makensis` 需在 `PATH` 中，或用 `-Makensis` 指定。已验证的安装包为 23,513,024 字节（SHA-256 `AF6ED34F149459A36F24BF620E75D7CD54677272A5D35F19B6D3BB1C715F019F`），安装 119 个文件（85,969,363 字节）；静默安装到干净的 `/D` 目标目录退出码 0，并生成该目录树。覆盖安装上一版 0.1.0 也退出码 0，并替换了可执行文件；静默卸载退出码 0，安装目录被移除。在默认 `%LOCALAPPDATA%` 位置（不带 `/D`）静默安装也退出码 0，写入 HKCU 卸载项，并创建含程序与卸载快捷方式的开始菜单文件夹；程序运行时，静默安装与 `uninstall.exe /S _?=$INSTDIR` 均退出码 2，且可执行文件未变；静默卸载移除了安装目录、快捷方式与注册表项，重新安装后为 119 个文件（85,969,363 字节）。系统级安装、代码签名、其他 Windows 版本与升级时的旧文件清理仍未验证。`%APPDATA%\DreamNight\Bugshot` 中的会话数据不会被删除。安装包没有代码签名，SmartScreen 可能提示。

`--demo` 加载合成截图；`--size 1440x900` 设置窗口尺寸；`--screenshot <path>` 写出窗口截图后退出；`--no-tray` 不创建托盘，关闭即退出。`--view fit|<percent>` 和 `--pan X,Y` 为截图设置画布视图，百分比限制在 10–800；`--library` 在启动后打开会话资产库。测试覆盖坐标映射、撤销/重做、不透明脱敏、会话校验、导出工件、真实桌面捕获、物理像素选区裁剪，UIA 快照序列化与真实探测，窗口捕获的异步执行路径，重复捕获句柄检查（6 次预热后 80 次测量，GDI/USER 增长不超过 8），DNDL token 值，已注册快捷键与工具的可访问名称，托盘菜单与关闭/恢复/回退策略，以指针为锚点的缩放/平移及边界夹取，200% 下绘制标注并撤销/重做，会话排序与损坏条目，资产库删除确认与取消，路径穿越与符号链接拒绝，打开选中会话进入编辑器，还有 MCP stdio 服务（真实子进程往返、未知工具、损坏与篡改会话、路径逃逸和 junction）。无显示环境使用 offscreen 平台插件。四个 Qt Test 套件全部通过：50 个 QtTest 条目，0 failed、0 skipped；`ctest` 报告 100% tests passed，退出码 0。

已知限制：混合 DPI 的多显示器实机环境尚未验证；GDI 捕获对受保护或硬件加速内容可能返回黑帧；选区覆盖层是普通顶层窗口，可能无法覆盖独占全屏应用；`PrintWindow` 是同步调用且无法取消，目标窗口无响应时捕获线程可能在窗口关闭后仍未结束。WINDOW 菜单只列出可见且有标题的顶层窗口。Qt MCP 服务是只读的，只通过 stdio 访问本地会话，不做身份认证；它不是 Electron HTTP/SSE 服务的替代品。DNDL 界面只在单台 125% 显示器上检查过 1440x900、1280x820 与 980x640 最小尺寸；其他缩放比例、混合 DPI 桌面和真实屏幕阅读器仍未验证。捕获句柄测试只采样 GDI 与 USER 对象数，不覆盖 GPU 资源，也不能证明其他资源不会泄漏。Qt 外壳没有动画状态转换，因此未使用 DNDL 动效 token。Windows 安装包未签名且按用户安装。已在单台 Windows 11 上验证自定义 `/D` 目录与默认 `%LOCALAPPDATA%` 位置的安装、覆盖升级、卸载与重装；默认位置同时验证了 HKCU 卸载项、开始菜单快捷方式及清理、程序运行时的安装保护。系统级安装、代码签名、其他 Windows 版本与升级时的旧文件清理仍未验证。未提交托盘截图，真实鼠标点击托盘菜单（包括退出）未自动化，已实际走通 UI Automation 调用路径；单实例请求走每用户本地套接字，没有身份认证。Explorer 重启后的托盘图标和其他桌面外壳未验证。缩放/平移视图通过 `--view`/`--pan` 截图和 QtTest 验证；真实滚轮、中键拖动、Space+左键拖动和触控板未自动化。会话资产库只有一个根目录（每用户会话目录），界面不能配置；损坏检测只读清单与图片头/尺寸，不校验完整 PNG 数据或每个注释；删除是永久操作，只允许一级子目录，且不会与其他进程的并发修改加锁。删除确认面板由 QtTest 驱动，真实鼠标点击该面板未自动化。

## 快速开始

### 下载安装

从 [Releases](https://github.com/dreamnight16/bugshot/releases) 下载最新安装包。

Releases 中的安装包是 Electron 版本；Qt 预览版的本地安装包需按上文从源码构建。

| 平台 | 安装包 |
|------|--------|
| Windows | `.exe`（NSIS 安装程序） |
| macOS | `.dmg` |
| Linux | `.AppImage` |

### 从源码构建

```bash
git clone https://github.com/dreamnight16/bugshot
cd bugshot
npm install
npm run dev      # 开发模式
npm run build    # 生产构建
npm run dist     # 打包安装程序
```

**环境要求：** Node.js ≥ 20，npm ≥ 10

## 使用说明

### 快捷键

| 全局快捷键 | 功能 |
|-----------|------|
| `Ctrl+Shift+P` | 截取全屏 |
| `Ctrl+Shift+R` | 区域截取 |
| `Ctrl+Shift+W` | 窗口截取 |
| `Ctrl+Z` / `Ctrl+Shift+Z` | 撤销 / 重做 |

| 应用内快捷键 | 功能 |
|-------------|------|
| `P` / `A` / `R` / `F` | 切换工具：标注 / 箭头 / 矩形 / 画笔 |
| `Esc` | 取消选择 |
| 滚轮 | 缩放 |
| Shift + 拖拽 | 平移 |

### 工具说明

- **标注点** — 放置带编号的标记。点击添加备注，拖拽移动位置。
- **箭头** — 从一个点画箭头到另一个点。
- **矩形框** — 画虚线矩形框高亮区域。
- **自由画笔** — 自由绘制自定义标注。

### 导出格式

- **复制（Markdown）** — 包含坐标、备注、区域裁剪、颜色和 UIA 元素树。可粘贴到工单或代码审查工具中。
- **截图（PNG）** — 保存合成标注后的图片。
- **JSON** — 保存结构化会话数据。

## MCP 协议

BugShot 可在 `http://127.0.0.1:3846` 运行本地 MCP 兼容的 JSON-RPC 服务器。

### 可用工具

| 工具 | 说明 |
|------|------|
| `list_annotations` | 列出所有活动标注点和绘图 |
| `get_screenshot` | 获取当前截图元数据 |
| `resolve_annotation` | 标记标注为已解决（从列表中移除） |
| `get_context` | 获取供人工或外部工具使用的结构化 Markdown 上下文 |

### 快速测试

```bash
# BugShot
curl -s http://127.0.0.1:3846/mcp \
  -H "Content-Type: application/json" \
  -d '{"method":"tools/list","id":1}'

# BugShot
curl -s http://127.0.0.1:3846/mcp \
  -H "Content-Type: application/json" \
  -d '{"method":"tools/call","id":2,"params":{"name":"list_annotations"}}'
```

### 环境变量

| 变量 | 默认值 | 说明 |
|------|--------|------|
| `UIPIN_MCP_PORT` | `3846` | MCP 服务器端口 |

## 项目结构

```
bugshot/
├── electron/              # Electron 主进程
├── src/                   # React 渲染进程
│   ├── components/        # UI 组件
│   ├── hooks/             # 自定义 Hooks
│   ├── lib/               # 纯函数工具模块
│   └── i18n/              # 国际化资源
└── .github/workflows/     # CI/CD
```

## 参与贡献

请参阅 [CONTRIBUTING.md](CONTRIBUTING.md)。

## 开源协议

MIT — 详见 [LICENSE](LICENSE)。

---

- [English](README.md)
- [繁體中文](README.zh-Hant.md)
- [日本語](README.ja.md)
