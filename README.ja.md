[English](README.md) · [简体中文](README.zh-CN.md) · [繁體中文](README.zh-Hant.md) · [日本語](README.ja.md)

# BugShot

Windows 向けの UI 不具合キャプチャツール。ディスプレイ、範囲、ウィンドウを撮影し、マークとメモを追加して PNG、Markdown、JSON に書き出す.

![BugShot メインウィンドウ](qt/docs/screenshots/dndl4/editor-paper-1440.png)

Release ビルド、論理サイズ 1440x900、表示倍率 125%、PNG は 1800x1125。terminal テーマ: [1440x900](qt/docs/screenshots/dndl4/editor-terminal-1440.png)。コンパクトレイアウト: [1024x720](qt/docs/screenshots/dndl4/editor-paper-compact.png)。セッションライブラリ: [1440x900](qt/docs/screenshots/dndl4/library-paper-1440.png)。

## 機能

- ディスプレイ、範囲、ウィンドウの 3 種類のキャプチャ。
- ピン、矢印、矩形、フリーハンド、不透明マスク。元に戻す、やり直しに対応。
- 前面ウィンドウの UI Automation ツリーを読み取り、セッションと Markdown レポートに保存。
- セッションの保存と読み込み。セッションライブラリは撮影時刻、画像サイズ、マーク数を表示。
- 注釈付き PNG、Markdown レポート、JSON セッションの書き出し。
- DNDL 4.0 の paper と terminal テーマ。ダークなコマンドヘッダー、200px のツールレール、直角、3 種類のフォントロール（Noto Sans SC、Saira、IBM Plex Mono）、24/30/36/44/48 のコントロール高。
- システムトレイ、トレイへの格納、単一インスタンスの呼び出し。
- 読み取り専用の MCP stdio サーバー。

## 動作環境

- Windows 10/11 x64。
- ソースビルド: MSYS2 UCRT64、GCC、CMake、Ninja、Qt 6.11。
- 設定時に dreamnight-design の DNDL 4.0 Qt トークンヘッダー（215 トークン）が必要。

## インストール

[Releases](https://github.com/dreamnight16/bugshot/releases) から [`Bugshot-1.2.1-win64-setup.exe`](https://github.com/dreamnight16/bugshot/releases/download/qt-v1.2.1/Bugshot-1.2.1-win64-setup.exe) を取得。現在のユーザー向けに `%LOCALAPPDATA%\Programs\Bugshot` へインストールし、管理者権限は不要。署名なしのため SmartScreen の警告が出る場合がある。

公開中の 1.2.1 インストーラーは DNDL 4.0 移行前のもので、以前のインターフェースのままです。DNDL 4.0 のインターフェースはソースからビルドしてください。

サイレントインストール: `setup.exe /S`。サイレントアンインストール: `uninstall.exe /S`。

## ビルド

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,qt6-base}
export PATH="$MSYSTEM_PREFIX/bin:$PATH"
cmake -S qt -B qt/build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="$MSYSTEM_PREFIX" \
  -DBUGSHOT_DNDL_QT_DIR="$PWD/../dreamnight-design/dist/qt"
cmake --build qt/build --parallel
ctest --test-dir qt/build --output-on-failure
```

ポータブルパッケージ: `qt/scripts/package-windows.ps1`。インストーラー: `qt/installer/package-installer.ps1`。`windeployqt` を起動できない場合は `-RuntimeFrom <dir>` を指定する。

## 使い方

| ショートカット | 操作 |
|---|---|
| Ctrl+Shift+1 | カーソル位置のディスプレイをキャプチャ |
| Ctrl+Shift+2 | 範囲をキャプチャ |
| V / A / R / F / P / X | 選択 / 矢印 / 矩形 / フリーハンド / ピン / マスク |
| Ctrl+Z、Ctrl+Y | 元に戻す、やり直し |
| Ctrl+0、Ctrl+1、Ctrl+=、Ctrl+- | フィット、100%、拡大、縮小 |
| Ctrl+L | セッションライブラリ |
| Ctrl+S、Ctrl+O | セッションを保存、最新のセッションを開く |
| Ctrl+Shift+E | バンドルを書き出す |
| Delete | 選択したマークを削除 |
| Esc | セッションライブラリを閉じる、ポップアップを閉じる、範囲キャプチャをキャンセル |

ウィンドウキャプチャと UI Automation のプローブはトップバーの `WINDOW`、`UIA` ボタンから開始します。キーボードショートカットはありません。

`--demo` は合成キャプチャを読み込む。`--size 1440x900` はウィンドウサイズを設定する。`--screenshot <path>` は PNG を書き出して終了する。`--library` は起動後にセッションライブラリを開く。`--theme terminal` は terminal テーマで起動する。

## MCP サーバー

`qt/build/bugshot_mcp.exe --sessions-dir <directory>` は stdin/stdout で JSON-RPC 2.0 を提供し、保存済みセッションを読み取る。読み取り専用で、ポートを開かない。ツール: `list_sessions`、`read_session`、`read_annotations`。

## 制限

- 異なる DPI が混在するマルチディスプレイ環境は未検証。
- GDI キャプチャは保護されたコンテンツやハードウェア加速されたコンテンツで黒いフレームを返す場合がある。
- オーバーレイは排他的な全画面アプリを覆えない場合がある。
- UI Automation は前面ウィンドウを 1 回読み取り、深さ 4、ノード 200 までに制限される。
- インストーラーは未署名で、現在のユーザー向け。システム全体へのインストール、コード署名、他の Windows バージョンは未検証。
- インターフェースは英語のみ。自動更新は未実装。
- クラッシュレポートとテレメトリはない。

## ドキュメント

- [技術リファレンス](qt/README.md)
- [変更履歴](CHANGELOG.md)
- [コントリビュート](CONTRIBUTING.md)
- [セキュリティ](SECURITY.md)

## ライセンス

MIT。[LICENSE](LICENSE) を参照。
