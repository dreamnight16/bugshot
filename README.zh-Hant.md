[English](README.md) · [简体中文](README.zh-CN.md) · [繁體中文](README.zh-Hant.md) · [日本語](README.ja.md)

# BugShot

Windows 桌面 UI 問題截圖工具。截取螢幕、區域或視窗，加入標記與備註，匯出 PNG、Markdown 和 JSON。

![BugShot 主視窗](qt/docs/screenshots/dndl4/editor-paper-1440.png)

Release 建置，邏輯尺寸 1440x900，顯示縮放 125%，PNG 為 1800x1125。終端主題：[1440x900](qt/docs/screenshots/dndl4/editor-terminal-1440.png)。緊湊版面：[1024x720](qt/docs/screenshots/dndl4/editor-paper-compact.png)。工作階段庫：[1440x900](qt/docs/screenshots/dndl4/library-paper-1440.png)。

## 功能

- 螢幕、區域、視窗三種截圖方式。
- 圖釘、箭頭、矩形、自由繪製、不透明遮擋；支援復原與重做。
- 讀取前景視窗的 UI Automation 樹，存入工作階段與 Markdown 報告。
- 儲存、開啟工作階段；工作階段庫顯示截圖時間、影像尺寸和標記數量。
- 匯出含標記的 PNG、Markdown 報告和 JSON 工作階段。
- DNDL 4.0 紙面與終端主題：深色命令頂列、200px 工具導軌、直角、三種字體角色（Noto Sans SC、Saira、IBM Plex Mono）、24/30/36/44/48 控制項高度。
- 系統匣、關閉到系統匣、單一實例喚醒。
- 唯讀 MCP stdio 服務。

## 環境

- Windows 10/11 x64。
- 原始碼建置：MSYS2 UCRT64，GCC、CMake、Ninja、Qt 6.11。
- 設定時需要 dreamnight-design 的 DNDL 4.0 Qt token 標頭檔（215 個 token）。

## 安裝

從 [Releases](https://github.com/dreamnight16/bugshot/releases) 下載 [`Bugshot-1.2.1-win64-setup.exe`](https://github.com/dreamnight16/bugshot/releases/download/qt-v1.2.1/Bugshot-1.2.1-win64-setup.exe)。安裝器為目前使用者安裝，寫入 `%LOCALAPPDATA%\Programs\Bugshot`，不需要提高權限。安裝器未簽章，SmartScreen 可能提示。

已發布的 1.2.1 安裝器早於 DNDL 4.0 遷移，仍使用舊版介面；DNDL 4.0 介面目前需從原始碼建置。

靜默安裝：`setup.exe /S`。靜默解除安裝：`uninstall.exe /S`。

## 建置

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,qt6-base}
export PATH="$MSYSTEM_PREFIX/bin:$PATH"
cmake -S qt -B qt/build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="$MSYSTEM_PREFIX" \
  -DBUGSHOT_DNDL_QT_DIR="$PWD/../dreamnight-design/dist/qt"
cmake --build qt/build --parallel
ctest --test-dir qt/build --output-on-failure
```

可攜包：`qt/scripts/package-windows.ps1`。安裝器：`qt/installer/package-installer.ps1`。`windeployqt` 無法啟動時，兩者都接受 `-RuntimeFrom <dir>`。

## 使用

| 快速鍵 | 操作 |
|---|---|
| Ctrl+Shift+1 | 截取游標所在螢幕 |
| Ctrl+Shift+2 | 截取區域 |
| V / A / R / F / P / X | 選取 / 箭頭 / 矩形 / 自由繪製 / 圖釘 / 遮擋 |
| Ctrl+Z、Ctrl+Y | 復原、重做 |
| Ctrl+0、Ctrl+1、Ctrl+=、Ctrl+- | 適應、100%、放大、縮小 |
| Ctrl+L | 工作階段庫 |
| Ctrl+S、Ctrl+O | 儲存工作階段、開啟最近的工作階段 |
| Ctrl+Shift+E | 匯出組合包 |
| Delete | 刪除選取的標記 |
| Esc | 離開工作階段庫、關閉彈出視窗、取消區域截取 |

截取視窗與 UI Automation 探測由頂列的 `WINDOW`、`UIA` 按鈕啟動，沒有鍵盤快速鍵。

`--demo` 載入合成截圖。`--size 1440x900` 設定視窗尺寸。`--screenshot <path>` 寫出 PNG 後結束。`--library` 啟動後開啟工作階段庫。`--theme terminal` 以終端主題啟動。

## MCP 服務

`qt/build/bugshot_mcp.exe --sessions-dir <directory>` 透過 stdin/stdout 提供 JSON-RPC 2.0，讀取已儲存的工作階段。服務唯讀，不監聽埠。工具：`list_sessions`、`read_session`、`read_annotations`。

## 限制

- 混合 DPI 的多螢幕環境未測試。
- GDI 截圖對受保護或硬體加速內容可能傳回黑畫面。
- 遮罩視窗可能無法覆蓋獨占全螢幕應用程式。
- UI Automation 只讀取一次前景視窗，深度上限 4，節點上限 200。
- 安裝器未簽章，只做目前使用者安裝。系統級安裝、程式碼簽章與其他 Windows 版本未驗證。
- 介面僅英文。未實作自動更新。
- 沒有當機回報與遙測。

## 文件

- [技術參考](qt/README.md)
- [更新記錄](CHANGELOG.md)
- [貢獻指南](CONTRIBUTING.md)
- [安全政策](SECURITY.md)

## 授權

MIT，見 [LICENSE](LICENSE)。
