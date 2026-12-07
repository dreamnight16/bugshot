[English](README.md) · [简体中文](README.zh-CN.md) · [繁體中文](README.zh-Hant.md) · [日本語](README.ja.md)

---

# BugShot

[![CI](https://github.com/dreamnight16/bugshot/actions/workflows/ci.yml/badge.svg)](https://github.com/dreamnight16/bugshot/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)

**UI 問題の記録ツール。** 画面をキャプチャし、位置を示し、メモを追加してレポートを出力します。

## 使い方

スクリーンショットだけでは座標や状況が抜けて、問題の再現に手間がかかります。BugShot は画像、座標、メモ、UI 要素情報を一つのレポートにまとめます。別のツールから現在のセッションを読むときだけ、任意のローカル MCP サーバーを使います。

## 主な機能

- **3 種類のキャプチャ** — 全画面（`Ctrl+Shift+P`）、範囲指定（`Ctrl+Shift+R`）、ウィンドウ（`Ctrl+Shift+W`）
- **4 種類の注釈ツール** — ピン、矢印、矩形、フリーハンド
- **元に戻す/やり直し** — 50 ステップまで履歴を保持
- **ズームとパン** — スクロールでズーム、Shift+ドラッグでパン
- **MCP サーバー（Electron）** — 外部ツール用の任意のローカル JSON-RPC + SSE エンドポイント
- **エクスポート** — Markdown レポート、注釈付き PNG、JSON セッションデータ
- **UIA 統合** — 各ピン位置の Windows UI 要素名、型、クラス、祖先ツリーを読み取る
- **多言語対応** — English、简体中文、繁體中文、日本語
- **システムトレイ** — トレイに置いて実行を続ける
- **更新** — GitHub Releases から更新を確認

以上は Electron 版（v1.1.x）の機能で、現在の安定版です。

## ネイティブ Qt プレビュー

`qt/` は C++20 / Qt 6 によるデスクトップ版の書き直しです。現在は動作する縦切りスライスであり、Electron 版の置き換えではありません。Electron 版は安定版として残し、Qt 版でネイティブのキャプチャと編集を進めています。

![Bugshot Qt メインウィンドウ](qt/docs/qt-dndl-1440.png)

*Release ビルド、論理ウィンドウ 1440x900、表示スケール 125%、PNG は 1800x1125。*

実装済み：カーソルがあるディスプレイのキャプチャ、任意のディスプレイでの範囲ドラッグ選択、WINDOW メニューからの可視トップレベルウィンドウのキャプチャ、矢印・矩形・フリーハンド・番号付きピン・不透明マスク、元に戻す/やり直し、セッションの保存と最新セッションの再開、PNG + Markdown + JSON の書き出し、前面ウィンドウの UIA 要素ツリーを取得してセッションと Markdown レポートに保存、トークンロールから構成する DNDL 2.0 インターフェース。

Qt シェルは DNDL 2.0 のオブジェクト連鎖で組み立てている。選択中のマークツールがキャンバスの動作を決め、選択中のマークがインスペクターの 4 セクションすべての入力になり、コマンド・履歴・セッションの各グループは同じドキュメントを操作する。62px のコマンドバー、84px のツールレール、キャンバス、320px のインスペクターは独立したオブジェクト面であり、汎用ダッシュボードではない。領域ごとのオブジェクト表は `qt/README.md` にある。色、フォント、間隔、角丸は構成時に `dreamnight-design/dist/qt/dndl_tokens.h` から読み込む。合成デモ画像だけはキャプチャ内容の代役なので、リテラルなピクセルを保つ。

Qt 版は `bugshot_mcp` もビルドします。stdin/stdout で JSON-RPC 2.0 を話す読み取り専用の MCP サーバーで、GUI からは起動せず、ポートも開きません。`list_sessions` はセッションのメタデータを返し、`read_session` はマニフェストと画像パスを検証してバイト数と SHA-256 を報告し、`read_annotations` は注釈を返します。未知のツール、絶対パス、`..` を含むパス、シンボリックリンク、ジャンクションは拒否します。stdout はプロトコルメッセージだけ、stderr は起動行だけです。1 メッセージの上限は 1 MiB で、リクエストは順番に処理します。`qt/build/bugshot_mcp.exe --sessions-dir <ディレクトリ>` で起動します。省略時は Qt 版のセッションディレクトリを使います。キャプチャ、書き込み、エクスポートのツールは提供しません。

未実装：トレイ、自動更新、ズーム/パン。Qt 版の UI は現時点では英語のみです。

### ビルド（Windows、MSYS2 UCRT64）

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,qt6-base}
export PATH="$MSYSTEM_PREFIX/bin:$PATH"
cmake -S qt -B qt/build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="$(cygpath -m "$MSYSTEM_PREFIX")" \
  -DBUGSHOT_DNDL_QT_DIR="$(cygpath -m "$PWD/../dreamnight-design/dist/qt")"
cmake --build qt/build --parallel
ctest --test-dir qt/build --output-on-failure
```

MSYS2 のプレフィックスを `PATH` に追加したシェルで `qt/scripts/package-windows.ps1` を実行すると、ポータブル フォルダーと zip（Qt DLL、プラグイン、MinGW/ICU ランタイムの閉包）を生成します。出力は `qt/dist/Bugshot/` と `qt/dist/Bugshot-0.1.0-win64-portable.zip` です。確認済みのパッケージは 44 ファイル、展開後 87,587,579 バイト、zip は 35,939,383 バイトでした。展開後に `PATH` を `C:\Windows\system32;C:\Windows` だけにしても、`--demo --screenshot` は終了コード 0 で 1800x1125 の PNG（125% で 1440x900 の論理サイズ）を書き出しました。

Qt 版では `qt/installer/package-installer.ps1` でユーザー単位の Windows インストーラーもビルドできます。ポータブル版のファイルに Qt、MinGW、ICU、フォントのライセンスを加えてステージし、NSIS で `qt/dist/Bugshot-0.1.0-win64-setup.exe` を生成します。`makensis` は `PATH` に置くか `-Makensis` で指定します。確認済みのインストーラーは 24,759,869 バイトで、120 ファイル（88,212,150 バイト）を `%LOCALAPPDATA%\Programs\Bugshot` にインストールし、スタート メニューのフォルダーとアンインストール用レジストリ キーを作成しました。サイレント インストールは終了コード 0、インストール後の実行ファイルが生成した 1800x1125 PNG は上記と同一、サイレント アンインストールは終了コード 0 で、インストール ディレクトリ、スタート メニューのフォルダー、レジストリ キーは残りませんでした。アプリの実行中はサイレント インストールが終了コード 2 で拒否され、既存のインストールは変更されません。サイレント アンインストールも拒否されますが、NSIS の既定のランチャーは自身を `%TEMP%` にコピーするため、何も削除されなくても 0 を返すことがあります。先にアプリを終了するか、`uninstall.exe /S _?=$INSTDIR` で終了コード 2 を取得してください（このインプレース形式では `uninstall.exe` が残ります）。`%APPDATA%\DreamNight\Bugshot` のセッション データは削除しません。インストーラーはコード署名されておらず、SmartScreen の警告が出る場合があります。

`--demo` は合成キャプチャを読み込み、`--size 1440x900` はウィンドウサイズを設定し、`--screenshot <path>` はウィンドウ画像を書き出して終了します。テストは座標変換、元に戻す/やり直し、不透明マスク、セッション検証、書き出し成果物、実デスクトップのキャプチャ、物理ピクセルでの範囲切り出し、メインウィンドウからのセッション保存、UIA スナップショットのシリアライズと実プローブ、ウィンドウキャプチャの非同期実行経路、反復キャプチャのハンドル検査（6 回のウォームアップ後に 80 回測定、GDI/USER の増加は 8 以下）、DNDL トークン値、登録済みショートカットとツールのアクセシブル名、MCP stdio サーバー（実際のサブプロセスとの往復、未知のツール、破損・改ざんされたセッション、パス脱出、ジャンクション）を対象としています。ヘッドレス環境では offscreen プラグインを使います。Windows では Qt Test が 38 passed、0 failed、0 skipped を報告します。

既知の制限：異なる DPI が混在するマルチディスプレイ実機は未検証です。GDI キャプチャは保護されたコンテンツやハードウェア アクセラレーションされたコンテンツで黒い画像を返す場合があります。範囲選択のオーバーレイは通常のトップレベル ウィンドウで、排他的全画面アプリを覆えない場合があります。`PrintWindow` は同期呼び出しでキャンセルできないため、対象ウィンドウが応答しない場合、ウィンドウを閉じた後もキャプチャ スレッドが残ることがあります。WINDOW メニューには可視でタイトルのあるトップレベル ウィンドウだけが表示されます。Qt MCP サーバーは読み取り専用で、stdio 経由でローカルのセッションだけを読むため認証はありません。Electron の HTTP/SSE サーバーの代替ではありません。DNDL インターフェースは 125% の 1 台のディスプレイで 1440x900、1280x820、最小サイズの 980x640 のみ確認しており、他のスケール、混在 DPI、実際のスクリーンリーダーでは未検証です。キャプチャ ハンドル検査は GDI と USER のオブジェクト数だけをサンプリングし、GPU リソースや他のリークの不在は保証しません。Qt シェルにはアニメーションする状態遷移がないため、DNDL のモーション トークンは使っていません。Windows インストーラーは未署名でユーザー単位です。上書きアップグレード、システム全体へのインストール、他の Windows バージョンは未検証です。

## クイックスタート

### ダウンロード

[Releases](https://github.com/dreamnight16/bugshot/releases) から最新のインストーラをダウンロード。

ここでリンクしているインストーラーは Electron 版です。Qt プレビュー版のローカル インストーラーは上記の手順でソースからビルドします。

| プラットフォーム | パッケージ |
|-----------------|-----------|
| Windows | `.exe`（NSIS インストーラ） |
| macOS | `.dmg` |
| Linux | `.AppImage` |

### ソースからビルド

```bash
git clone https://github.com/dreamnight16/bugshot
cd bugshot
npm install
npm run dev      # 開発モード
npm run build    # 本番ビルド
npm run dist     # インストーラのパッケージング
```

**要件：** Node.js ≥ 20、npm ≥ 10

## 使い方

### キーボードショートカット

| グローバル | アクション |
|-----------|----------|
| `Ctrl+Shift+P` | 全画面キャプチャ |
| `Ctrl+Shift+R` | 範囲指定キャプチャ |
| `Ctrl+Shift+W` | ウィンドウキャプチャ |
| `Ctrl+Z` / `Ctrl+Shift+Z` | 元に戻す / やり直し |

| アプリ内 | アクション |
|---------|----------|
| `P` / `A` / `R` / `F` | ツール切替：ピン / 矢印 / 矩形 / ペン |
| `Esc` | すべて選択解除 |
| スクロール | ズームイン/アウト |
| Shift + ドラッグ | パン |

### ツール

- **ピン** — 番号付きマーカーを配置。クリックでコメント追加、ドラッグで再配置。
- **矢印** — 始点から終点まで矢印を描画。
- **矩形** — 破線の矩形で領域をハイライト。
- **フリーハンド** — 自由にカスタムハイライトを描画。

### エクスポート形式

- **コピー（Markdown）** — 座標、メモ、切り抜き領域、色、UIA 要素ツリーを含みます。チケットやレビューに貼り付けて使えます。
- **スクリーンショット（PNG）** — 注釈を重ねた画像を保存します。
- **JSON** — セッションデータを構造化形式で保存します。

## MCP プロトコル

BugShot は `http://127.0.0.1:3846` で任意の MCP 互換 JSON-RPC サーバーを実行できます。

### ツール一覧

| ツール | 説明 |
|------|-------------|
| `list_annotations` | アクティブな注釈ピンと描画の一覧 |
| `get_screenshot` | 現在のスクリーンショットのメタデータ |
| `resolve_annotation` | 注釈を解決済みとしてマーク（リストから削除） |
| `get_context` | 人または外部ツール向けの構造化 Markdown コンテキスト |

### 動作確認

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

### 環境変数

| 変数 | デフォルト | 説明 |
|------|--------|-------------|
| `UIPIN_MCP_PORT` | `3846` | MCP サーバーのポート番号 |

## アーキテクチャ

```
bugshot/
├── electron/              # Electron メインプロセス
├── src/                   # React レンダラープロセス
│   ├── components/        # UI コンポーネント
│   ├── hooks/             # カスタム React Hooks
│   ├── lib/               # 純粋なユーティリティモジュール
│   └── i18n/              # 国際化リソース
└── .github/workflows/     # CI/CD
```

## 開発

```bash
npm install           # 依存関係のインストール
npm run dev           # 開発モードで起動
npm run typecheck     # 型チェック
npm run lint          # リント
npm test              # テスト実行
npm run build         # 本番ビルド
npm run dist          # 配布用にパッケージング
```

## コントリビューション

[CONTRIBUTING.md](CONTRIBUTING.md) を参照してください。

## ライセンス

MIT — [LICENSE](LICENSE) を参照。

---

- [English](README.md)
- [简体中文](README.zh-CN.md)
- [繁體中文](README.zh-Hant.md)
