[English](README.md) · [简体中文](README.zh-CN.md) · [繁體中文](README.zh-Hant.md) · [日本語](README.ja.md)

# BugShot

Windows 桌面 UI 问题截图工具。截取显示器、区域或窗口，添加标记与备注，导出 PNG、Markdown 和 JSON。

![BugShot 主窗口](qt/docs/screenshots/dndl4/editor-paper-1440.png)

Release 构建，逻辑尺寸 1440x900，显示缩放 125%，PNG 为 1800x1125。终端主题：[1440x900](qt/docs/screenshots/dndl4/editor-terminal-1440.png)。紧凑布局：[1024x720](qt/docs/screenshots/dndl4/editor-paper-compact.png)。会话库：[1440x900](qt/docs/screenshots/dndl4/library-paper-1440.png)。

## 功能

- 显示器、区域、窗口三种截图方式。
- 图钉、箭头、矩形、自由绘制、不透明遮挡；支持撤销与重做。
- 读取前台窗口的 UI Automation 树，存入会话与 Markdown 报告。
- 保存、打开会话；会话库显示截图时间、图像尺寸和标记数量。
- 导出带标记的 PNG、Markdown 报告和 JSON 会话。
- DNDL 4.0 纸面与终端主题：深色命令顶栏、200px 工具导轨、直角、三种字体角色（Noto Sans SC、Saira、IBM Plex Mono）、24/30/36/44/48 控件高度。
- 系统托盘、关闭到托盘、单实例唤醒。
- 只读 MCP stdio 服务。

## 环境

- Windows 10/11 x64。
- 源码构建：MSYS2 UCRT64，GCC、CMake、Ninja、Qt 6.11。
- 配置时需要 dreamnight-design 的 DNDL 4.0 Qt token 头文件（215 个 token）。

## 安装

从 [Releases](https://github.com/dreamnight16/bugshot/releases) 下载 [`Bugshot-1.2.1-win64-setup.exe`](https://github.com/dreamnight16/bugshot/releases/download/qt-v1.2.1/Bugshot-1.2.1-win64-setup.exe)。安装器为当前用户安装，写入 `%LOCALAPPDATA%\Programs\Bugshot`，不需要提权。安装器未签名，SmartScreen 可能提示。

已发布的 1.2.1 安装器早于 DNDL 4.0 迁移，仍使用旧版界面；DNDL 4.0 界面目前需从源码构建。

静默安装：`setup.exe /S`。静默卸载：`uninstall.exe /S`。

## 构建

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,qt6-base}
export PATH="$MSYSTEM_PREFIX/bin:$PATH"
cmake -S qt -B qt/build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="$MSYSTEM_PREFIX" \
  -DBUGSHOT_DNDL_QT_DIR="$PWD/../dreamnight-design/dist/qt"
cmake --build qt/build --parallel
ctest --test-dir qt/build --output-on-failure
```

便携包：`qt/scripts/package-windows.ps1`。安装器：`qt/installer/package-installer.ps1`。`windeployqt` 无法启动时，两者都接受 `-RuntimeFrom <dir>`。

## 使用

| 快捷键 | 操作 |
|---|---|
| Ctrl+Shift+1 | 截取鼠标所在显示器 |
| Ctrl+Shift+2 | 截取区域 |
| V / A / R / F / P / X | 选择 / 箭头 / 矩形 / 自由绘制 / 图钉 / 遮挡 |
| Ctrl+Z、Ctrl+Y | 撤销、重做 |
| Ctrl+0、Ctrl+1、Ctrl+=、Ctrl+- | 适应、100%、放大、缩小 |
| Ctrl+L | 会话库 |
| Ctrl+S、Ctrl+O | 保存会话、打开最近的会话 |
| Ctrl+Shift+E | 导出包 |
| Delete | 删除选中的标记 |
| Esc | 退出会话库、关闭弹窗、取消区域截取 |

截取窗口与 UI Automation 探测由顶栏的 `WINDOW`、`UIA` 按钮启动，没有键盘快捷键。

`--demo` 载入合成截图。`--size 1440x900` 设置窗口尺寸。`--screenshot <path>` 写出 PNG 后退出。`--library` 启动后打开会话库。`--theme terminal` 以终端主题启动。

## MCP 服务

`qt/build/bugshot_mcp.exe --sessions-dir <directory>` 通过 stdin/stdout 提供 JSON-RPC 2.0，读取已保存的会话。服务只读，不监听端口。工具：`list_sessions`、`read_session`、`read_annotations`。

## 限制

- 混合 DPI 的多显示器环境未测试。
- GDI 截图对受保护或硬件加速内容可能返回黑帧。
- 遮罩窗口可能无法覆盖独占全屏应用。
- UI Automation 只读取一次前台窗口，深度上限 4，节点上限 200。
- 安装器未签名，只做当前用户安装。系统级安装、代码签名与其他 Windows 版本未验证。
- 界面仅英文。未实现自动更新。
- 没有崩溃上报与遥测。

## 文档

- [技术参考](qt/README.md)
- [更新日志](CHANGELOG.md)
- [贡献指南](CONTRIBUTING.md)
- [安全策略](SECURITY.md)

## 许可

MIT，见 [LICENSE](LICENSE)。
