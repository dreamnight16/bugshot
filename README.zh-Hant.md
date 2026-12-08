[English](README.md) · [简体中文](README.zh-CN.md) · [繁體中文](README.zh-Hant.md) · [日本語](README.ja.md)

---

# BugShot

[![CI](https://github.com/dreamnight16/bugshot/actions/workflows/ci.yml/badge.svg)](https://github.com/dreamnight16/bugshot/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)

**UI 問題取證工具。** 擷取畫面、標出位置、補充備註，匯出報告。

## 工作流程

普通截圖常常缺少座標和上下文，重現問題時還要來回確認。BugShot 把截圖、座標、備註和 UI 元素資訊放在同一份報告裡。需要外部工具讀取目前工作階段時，再啟用可選的本機 MCP 服務。

## 功能特性

- **3 種擷取模式** — 全螢幕（`Ctrl+Shift+P`）、區域（`Ctrl+Shift+R`）、視窗（`Ctrl+Shift+W`）
- **4 種標註工具** — 標註點、箭頭、矩形框、自由畫筆
- **復原/重做** — 保留 50 步歷程記錄
- **縮放與平移** — 滾輪縮放，Shift+拖曳平移
- **MCP 伺服器（Electron）** — 可選的本機 JSON-RPC + SSE 端點，供外部工具讀取工作階段
- **匯出格式** — Markdown 報告、標註截圖 PNG、JSON 工作階段資料
- **UIA 整合** — 讀取每個標註點對應的 Windows UI 元素名稱、類型、類別名稱和祖先樹
- **多語言** — English、简体中文、繁體中文、日本語
- **系統托盤** — 放在托盤中繼續執行
- **更新** — 從 GitHub Releases 檢查新版本

以上為 Electron 版（v1.1.x）的功能，也是目前的穩定發行版本。

## 原生 Qt 預覽版

`qt/` 是 C++20 / Qt 6 的桌面重寫，目前是可運作但尚未完成的重構切片，不取代 Electron 穩定版。Electron 版繼續作為穩定發行，Qt 版逐步完善原生擷取與編輯流程。

![Bugshot Qt 主視窗](qt/docs/qt-dndl-1440.png)

*Release 建置，邏輯視窗 1440x900，顯示縮放 125%，PNG 實際為 1800x1125。*

檢視檢查：[適應視窗](qt/docs/qt-view-fit-1440.png)、[100%](qt/docs/qt-view-100-1440.png)、[200%](qt/docs/qt-view-200-1440.png)、[100% 平移](qt/docs/qt-view-pan-1440.png)。四張都來自同一建置，均為 1800x1125。

工作階段資產庫：[1440x900](qt/docs/qt-library-1440.png)、[980x640](qt/docs/qt-library-980.png)。兩張都來自同一 Release 建置，列表中是先前透過介面 SAVE 存下的三個真實工作階段。

已實作：擷取游標所在的顯示器；在任意顯示器上拖曳選取範圍；從 WINDOW 選單擷取可見的頂層視窗；箭頭、矩形、自由畫筆、編號標註點、不透明遮蔽塊；復原/重做；儲存工作階段、開啟最近工作階段；匯出 PNG + Markdown + JSON；讀取前景視窗的 UIA 元素樹並寫入工作階段與 Markdown 報告；由 token 角色建構的 DNDL 3.0 介面；系統匣選單（顯示/隱藏、擷取、區域、結束）；系統匣可用時關閉視窗只會隱藏；再次啟動時還原既有視窗；滾輪以指標為錨點在 10%–800% 內縮放；中鍵拖曳或 Space+左鍵拖曳平移；Ctrl+0 適應視窗，Ctrl+1 回到 100%，Ctrl+= / Ctrl+- 分級縮放；工作階段資產庫（LIBRARY 或 Ctrl+L）列出已儲存工作階段的擷取時間、影像尺寸和標註數，並可開啟選取的工作階段。

Qt 外殼依 DNDL 3.0 的物件鏈組織：選取的標註工具決定畫布畫什麼，選取的標註物件驅動檢查器的四個分區，命令、歷史與工作階段群組作用於同一份文件。62px 命令列、84px 工具軌、畫布和 320px 檢查器是各自獨立的物件面，不是通用儀表板。逐區物件表在 `qt/README.md`。顏色、字型、間距與圓角在設定階段從 `dreamnight-design/dist/qt/dndl_tokens.h` 讀取；合成示範圖保留字面像素，因為它代表被擷取的內容，而不是介面外觀。畫布將檢視變換與文件分開，命中測試和繪製共用同一套影像到控制項的座標映射，匯出讀取文件像素。畫布角標和頁尾顯示即時百分比以及 FIT/MANUAL。資產庫頁面讀取的是工作階段項目而不是文件物件：選取列驅動右側詳情和開啟/刪除動作，BACK 返回同一畫布。

Qt 版也會建置 `bugshot_mcp`：以 stdin/stdout 執行的唯讀 MCP 服務，使用 JSON-RPC 2.0，不由 GUI 啟動，也不監聽連接埠。`list_sessions` 回傳工作階段中繼資料，`read_session` 驗證清單與圖片路徑並回報位元組數和 SHA-256，`read_annotations` 回傳註解。未知工具、絕對路徑、含 `..` 的路徑、符號連結和 junction 都會被拒絕；stdout 只輸出協定訊息，stderr 只輸出啟動列。單一訊息上限 1 MiB，請求依序處理。執行 `qt/build/bugshot_mcp.exe --sessions-dir <目錄>`；省略參數時使用 Qt 版的工作階段目錄。服務不提供截圖、寫入或匯出工具。

Qt 版在 Windows 上建立系統匣圖示，選單包含顯示/隱藏、擷取、區域和結束。系統匣可用時，關閉視窗只會隱藏；結束會關閉視窗並終止程序。再次啟動時，若同一使用者的本機執行個體名稱已存在，新程序會向執行中的視窗送出 `show`，然後以結束碼 0 結束。`--no-tray` 關閉系統匣和單一執行個體握手，關閉視窗即結束；`--screenshot` 同樣不建立系統匣。平台回報沒有系統匣時，關閉走一般結束路徑。實際執行確認了 `WM_CLOSE` 後程序仍存活且視窗隱藏，以及第二次 `--demo` 啟動結束碼 0、原視窗恢復可見。倉庫未附上系統匣截圖。實際執行時開啟系統匣選單，透過 UI Automation 讀到顯示/隱藏、擷取、區域與結束四項，並觸發結束使程序終止；QtTest 涵蓋選單動作與關閉策略。真實滑鼠點擊選單項尚未自動化。

工作階段資產庫列出每使用者工作階段目錄下的一級子目錄。每列顯示來源、擷取時間、影像尺寸和標註數；空目錄顯示明確的空狀態。session.json 缺失、過大、無法解析、schema 版本不對、圖片路徑逃逸或圖片標頭無法讀取的目錄會標為 CORRUPT，不能開啟或刪除。OPEN 把選取的中繼資料與圖片載入編輯器，並清空復原歷史。刪除需要第二次確認，確認面板寫明工作階段名稱並說明不可恢復；儲存層拒絕根目錄本身、根目錄外路徑、newer/../older 這類詞法穿越、不是直接子目錄的絕對路徑，以及符號連結。方向鍵選取，Enter 開啟，Delete 進入確認，Escape 取消或返回畫布。--library 在啟動後直接開啟該頁，用於截圖檢查。Qt 介面目前僅有英文。

### 建置（Windows，MSYS2 UCRT64）

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,qt6-base}
export PATH="$MSYSTEM_PREFIX/bin:$PATH"
cmake -S qt -B qt/build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="$(cygpath -m "$MSYSTEM_PREFIX")" \
  -DBUGSHOT_DNDL_QT_DIR="$(cygpath -m "$PWD/../dreamnight-design/dist/qt")"
cmake --build qt/build --parallel
ctest --test-dir qt/build --output-on-failure
```

在已把 MSYS2 前綴加入 `PATH` 的 shell 中執行 `qt/scripts/package-windows.ps1`，可產生可攜目錄與 zip（含 Qt DLL、外掛以及 MinGW/ICU 執行階段閉包）。指令碼輸出 `qt/dist/Bugshot/` 與 `qt/dist/Bugshot-0.1.0-win64-portable.zip`。已驗證的包含 118 個檔案，解壓後 85,912,346 位元組，zip 為 34,456,843 位元組。將包解壓後僅保留 `C:\Windows\system32;C:\Windows` 的 `PATH` 啟動，`--demo --screenshot` 結束碼 0，產生 1800x1125 PNG（125% 縮放下 1440x900 邏輯尺寸）。

Qt 版也可用 `qt/installer/package-installer.ps1` 建置按使用者安裝的 Windows 安裝程式。指令碼會把可攜檔案與 Qt、MinGW、ICU、字型授權一起暫存，再呼叫 NSIS 產生 `qt/dist/Bugshot-0.1.0-win64-setup.exe`；`makensis` 需在 `PATH` 中，或以 `-Makensis` 指定。已驗證的安裝程式為 23,513,024 位元組（SHA-256 `AF6ED34F149459A36F24BF620E75D7CD54677272A5D35F19B6D3BB1C715F019F`），安裝 119 個檔案（85,969,363 位元組）；靜默安裝到乾淨的 `/D` 目標目錄結束碼 0，並產生該目錄樹。覆寫安裝上一版 0.1.0 也結束碼 0，並取代了可執行檔；靜默卸載結束碼 0，安裝目錄被移除。在預設 `%LOCALAPPDATA%` 位置（不帶 `/D`）靜默安裝也結束碼 0，寫入 HKCU 解除安裝項目，並建立含程式與解除安裝捷徑的開始功能表資料夾；程式執行時，靜默安裝與 `uninstall.exe /S _?=$INSTDIR` 均結束碼 2，且可執行檔未變；靜默解除安裝移除了安裝目錄、捷徑與登錄項目，重新安裝後為 119 個檔案（85,969,363 位元組）。系統級安裝、程式碼簽章、其他 Windows 版本與升級時的舊檔案清理仍未驗證。`%APPDATA%\DreamNight\Bugshot` 的工作階段資料不會刪除。安裝程式沒有程式碼簽章，SmartScreen 可能提示。

`--demo` 載入合成截圖；`--size 1440x900` 設定視窗尺寸；`--screenshot <path>` 寫出視窗截圖後結束；`--no-tray` 不建立系統匣，關閉即結束。`--view fit|<percent>` 和 `--pan X,Y` 為截圖設定畫布檢視，百分比限制在 10–800；`--library` 在啟動後開啟工作階段資產庫。測試涵蓋座標映射、復原/重做、不透明遮蔽、工作階段驗證、匯出產物、真實桌面擷取、物理像素選取裁切，UIA 快照序列化與真實探測，視窗擷取的非同步執行路徑，重複擷取控制代碼檢查（6 次預熱後 80 次測量，GDI/USER 成長不超過 8），DNDL token 值，已註冊快速鍵與工具的可存取名稱，系統匣選單與關閉/恢復/回退策略，以指標為錨點的縮放/平移及邊界夾取，200% 下繪製標註並復原/重做，工作階段排序與損壞項目，資產庫刪除確認與取消，路徑穿越與符號連結拒絕，開啟選取工作階段進入編輯器，還有 MCP stdio 服務（真實子程序往返、未知工具、損壞與遭竄改的工作階段、路徑逃逸和 junction）。無顯示環境使用 offscreen 平台外掛。四個 Qt Test 套件全部通過：50 個 QtTest 條目，0 failed、0 skipped；`ctest` 回報 100% tests passed，結束碼 0。

已知限制：混合 DPI 的多顯示器實機環境尚未驗證；GDI 擷取對受保護或硬體加速內容可能回傳黑畫面；選取覆蓋層是普通頂層視窗，可能無法覆蓋獨占全螢幕應用程式；`PrintWindow` 是同步呼叫且無法取消，目標視窗無回應時擷取執行緒可能在視窗關閉後仍未結束。WINDOW 選單只列出可見且有標題的頂層視窗。Qt MCP 服務是唯讀的，只透過 stdio 存取本機工作階段，不做身分驗證；它不是 Electron HTTP/SSE 服務的替代品。DNDL 介面只在單台 125% 顯示器上檢查過 1440x900、1280x820 與 980x640 最小尺寸；其他縮放比例、混合 DPI 桌面與真實螢幕閱讀器仍未驗證。擷取控制代碼測試只取樣 GDI 與 USER 物件數，不涵蓋 GPU 資源，也不能證明其他資源不會洩漏。Qt 外殼沒有動畫狀態轉換，因此未使用 DNDL 動效 token。Windows 安裝程式未簽章且按使用者安裝。已在單台 Windows 11 上驗證自訂 `/D` 目錄與預設 `%LOCALAPPDATA%` 位置的安裝、覆寫升級、解除安裝與重裝；預設位置同時驗證了 HKCU 解除安裝項目、開始功能表捷徑及清理、程式執行時的安裝保護。系統級安裝、程式碼簽章、其他 Windows 版本與升級時的舊檔案清理仍未驗證。未提交系統匣截圖，真實滑鼠點擊系統匣選單（包括結束）尚未自動化，已實際走通 UI Automation 呼叫路徑；單一執行個體請求走每使用者本機通訊端，沒有身分驗證。Explorer 重新啟動後的系統匣圖示與其他桌面殼層未驗證。縮放/平移檢視透過 `--view`/`--pan` 截圖和 QtTest 驗證；真實滾輪、中鍵拖曳、Space+左鍵拖曳和觸控板未自動化。工作階段資產庫只有一個根目錄（每使用者工作階段目錄），介面不能設定；損壞偵測只讀中繼資料與圖片標頭/尺寸，不校驗完整 PNG 資料或每個註解；刪除是永久操作，只允許一級子目錄，且不會與其他程序的並行修改加鎖。刪除確認面板由 QtTest 驅動，真實滑鼠點擊該面板未自動化。

## 快速開始

### 下載安裝

從 [Releases](https://github.com/dreamnight16/bugshot/releases) 下載最新安裝檔。

Releases 中的安裝檔是 Electron 版本；Qt 預覽版的本機安裝程式需依上文從原始碼建置。

| 平台 | 安裝檔 |
|------|--------|
| Windows | `.exe`（NSIS 安裝程式） |
| macOS | `.dmg` |
| Linux | `.AppImage` |

### 從原始碼建置

```bash
git clone https://github.com/dreamnight16/bugshot
cd bugshot
npm install
npm run dev      # 開發模式
npm run build    # 生產建置
npm run dist     # 封裝安裝程式
```

**環境需求：** Node.js ≥ 20，npm ≥ 10

## 使用說明

### 快捷鍵

| 全域快捷鍵 | 功能 |
|-----------|------|
| `Ctrl+Shift+P` | 擷取全螢幕 |
| `Ctrl+Shift+R` | 區域擷取 |
| `Ctrl+Shift+W` | 視窗擷取 |
| `Ctrl+Z` / `Ctrl+Shift+Z` | 復原 / 重做 |

| 應用內快捷鍵 | 功能 |
|-------------|------|
| `P` / `A` / `R` / `F` | 切換工具：標註 / 箭頭 / 矩形 / 畫筆 |
| `Esc` | 取消選擇 |
| 滾輪 | 縮放 |
| Shift + 拖曳 | 平移 |

### 工具說明

- **標註點** — 放置帶編號的標記。點擊新增備註，拖曳移動位置。
- **箭頭** — 從一個點畫箭頭到另一個點。
- **矩形框** — 畫虛線矩形框高亮區域。
- **自由畫筆** — 自由繪製自訂標註。

### 匯出格式

- **複製（Markdown）** — 包含座標、備註、區域裁剪、色彩和 UIA 元素樹。可貼到工單或程式碼審查工具中。
- **截圖（PNG）** — 儲存合成標註後的圖片。
- **JSON** — 儲存結構化工作階段資料。

## MCP 協定

BugShot 可在 `http://127.0.0.1:3846` 執行本機 MCP 相容的 JSON-RPC 伺服器。

### 可用工具

| 工具 | 說明 |
|------|------|
| `list_annotations` | 列出所有活動標註點和繪圖 |
| `get_screenshot` | 取得目前截圖元資料 |
| `resolve_annotation` | 標記標註為已解決（從列表中移除） |
| `get_context` | 取得供人工或外部工具使用的結構化 Markdown 上下文 |

### 快速測試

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

### 環境變數

| 變數 | 預設值 | 說明 |
|------|--------|------|
| `UIPIN_MCP_PORT` | `3846` | MCP 伺服器埠號 |

## 專案結構

```
bugshot/
├── electron/              # Electron 主程序
├── src/                   # React 渲染程序
│   ├── components/        # UI 元件
│   ├── hooks/             # 自訂 Hooks
│   ├── lib/               # 純函式工具模組
│   └── i18n/              # 國際化資源
└── .github/workflows/     # CI/CD
```

## 參與貢獻

請參閱 [CONTRIBUTING.md](CONTRIBUTING.md)。

## 開源協議

MIT — 詳見 [LICENSE](LICENSE)。

---

- [English](README.md)
- [简体中文](README.zh-CN.md)
- [日本語](README.ja.md)
