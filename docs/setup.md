# 環境構築の手順(Windows)

設計書 20章「環境構築チェックリスト」を、この PC 向けに具体的にした手順。上から順に進める。
**C ドライブの空きが少ないので、インストール先は必ず D ドライブを選ぶ。**
2026-12 に実際に動いた構成と、つまずいた点を反映済み(最後の「困ったとき」を参照)。

## 0. 事前の確認

- [ ] D ドライブの空きが **150GB 以上**あること(UE 本体 約60〜80GB、Visual Studio 約20GB、プロジェクトとキャッシュで数十GB)
- [ ] C ドライブの空きが **20GB 以上**あること(Visual Studio の共通部品と Windows の一時ファイルは、どうしても C に入る)

## 1. VR 機器(設計書 20章)

- [ ] Pimax Play で 8K X を **60Hz のネイティブモード**、視野角 Normal、描画品質 1.0 にする
- [ ] SteamVR の設定 →「OpenXR」で、現在の OpenXR ランタイムが **Pimax OpenXR** になっていることを確かめる
- [ ] 同じ画面の「OpenXR API レイヤーの管理」で、**OpenKneeboard をオフ** にする(フライトシムで使うときだけオンに戻し、終わったらオフに戻す)
- [ ] MSI Afterburner / RivaTuner など、画面に重ねて性能を表示するツールは、落ちるときは終了する

## 2. Unreal Engine を入れる

1. Epic Games Launcher を入れる(Epic のアカウントが必要。無料)
2. 「開発」→「ツール」→ Unreal Engine の **最新の 5.x の安定版**(5.8 以降。`Preview` は選ばない)をインストールする
3. 場所は **`D:\Epic Games`**
4. インストール後、「起動」の横の「…」→ **「モジュールとプラグインを管理」** で次を確かめる
   - **「テンプレートと機能パック」にチェックが入っている**(これがないと、テンプレートを選んでも中身の空のプロジェクトができる)
   - Android、iOS、Linux、デバッグ用シンボルは外してよい(容量の節約)

## 3. Visual Studio 2022 を入れる(C++ のビルドに必要)

1. 「Visual Studio 2022 Community」(無料)のインストーラーを入れる
2. 「ワークロード」で **「C++ によるゲーム開発」** にチェック。右の詳細で **Windows 11 SDK**(または 10 SDK)にもチェック
   - 「Unreal Engine インストーラー」は **外す**(Epic Games Launcher を入れ直そうとして失敗する)
   - 「Unreal Engine 用 IDE サポート」は、なければ飛ばしてよい
3. 「インストールの場所」タブで、Visual Studio IDE とダウンロードキャッシュを **D ドライブ** に変える

## 4. プロジェクトを作る

1. UE 5.8 を起動する
2. 「ゲーム」→ **「バーチャルリアリティ」**(5.8 では中身は「XR テンプレート」)を選ぶ
3. 右側の設定
   - プロジェクトの種類: **ブループリント**(C++ はあとから足す。手順8)
   - スターターコンテンツ: なし
   - プロジェクトの場所: `D:\Projects`
   - プロジェクト名: **`ProvingNight`**(初期値の `MyProject` のままにしない)
4. 「作成」を押す
5. コンテンツブラウザにテンプレートのフォルダ(XR テンプレートの素材)があり、マップ **`L_XRTemplate`** が開いていることを確かめる

## 5. プロジェクト設定(設計書 8章)

「編集」→「プロジェクト設定」の上の検索欄で項目名を検索すると早い。変えると再起動を求められる。

| 場所 | 項目 | 値 |
| --- | --- | --- |
| プラットフォーム → Windows → Targeted RHIs | Default RHI | **DirectX 12**(既定のまま。VR プレビューで落ちるときだけ DirectX 11 を試す) |
| エンジン → レンダリング → VR | Instanced Stereo | オン |
| エンジン → レンダリング → Forward Renderer | Forward Shading | オン |
| エンジン → レンダリング → Default Settings | Anti-Aliasing Method | MSAA(MSAA Count は 4x) |
| エンジン → レンダリング → Global Illumination | Dynamic Global Illumination Method | None(Lumen を使わない) |
| エンジン → レンダリング → Default Settings | Motion Blur | オフ |
| プロジェクト → マップ&モード | エディタのスタートアップマップ / ゲームのデフォルトマップ | `L_XRTemplate` |

- 反射メソッド(Reflection Method)が灰色で変えられないときは、そのまま(Screen Space)でよい。Forward Shading ではほぼ使われない
- DirectX 11 に切り替える必要があり、エディタが落ちて設定画面まで行けないときは、エディタを閉じてプロジェクトの `Config\DefaultEngine.ini` の末尾に次を追加する
  ```
  [/Script/WindowsTargetPlatform.WindowsTargetSettings]
  DefaultGraphicsRHI=DefaultGraphicsRHI_DX11
  ```
- 画面左上に性能表示ツールを出していれば、`D3D12` / `D3D11` の表示で、どちらで動いているか確かめられる

## 6. VR プレビューで確かめる

起動の順番は **Pimax Play → UE のエディタ**(SteamVR は使わない)。

- [ ] 再生ボタン横の「⋮」→「VR プレビュー」で 8K X に映る
- [ ] 両手が出て動く
- [ ] トリガーでテンプレートの銃を掴め、撃てる

## 7. Git につなぐ(このリポジトリ vrgame6 と合わせる)

Git と Git LFS が入っていること(Git for Windows には LFS が同梱されている)。
エディタを閉じてから、PowerShell で次を1行ずつ実行する。

```powershell
cd D:\Projects\ProvingNight
git init -b main
git lfs install
git remote add origin https://github.com/shuji30/vrgame6.git
git pull origin main
git add .
git commit -m "XR テンプレートから ProvingNight プロジェクトを作成"
git push -u origin main
```

- `git pull` で、このリポジトリの `CLAUDE.md`、`docs/`、`.gitignore`、`.gitattributes` がプロジェクトのフォルダに入る
- `.gitignore` により `Binaries/` `Intermediate/` `Saved/` `DerivedDataCache/` は上がらない
- `.uasset` などは LFS で上がる。GitHub の LFS には無料枠の上限があるので、容量が増えたら確認する

## 8. C++ を足す(設計書 21章のタスク1で行う)

- エディタの「ツール」→「新規 C++ クラス」でクラスを1つ追加すると、プロジェクトが C++ に切り替わる。モジュール名は `ProvingNight`
- ビルドが通り、エディタが開き直せることを確かめる

## 9. Blender(設計書 10章)

- [ ] Blender を入れる(場所は D ドライブ)
- [ ] 1m の立方体を FBX で書き出し、UE で 100 単位の大きさになることを確かめ、書き出し設定をプリセットに保存する

## 10. AI の接続(設計書 6章。PC で Claude Code を使うときだけ)

- [x] PC に Claude Code を入れ、`D:\Projects\ProvingNight` で起動する
- [x] 「Unreal MCP」と「All Toolsets」を有効にする(2026-12-06 済み。`ProvingNight.uproject` の `Plugins` に `ModelContextProtocol` と `AllToolsets` を追加した。エディタの「編集」→「プラグイン」で有効にしても同じ)
  - あわせて `PythonScriptPlugin` と `EditorScriptingUtilities` も有効にした(AI がエディタ上でアセットを作るときに使う)
- [x] `.mcp.json` を作る(2026-12-06 済み。Git には上げない。`.gitignore` 済み)
  - エディタのコンソールで `ModelContextProtocol.GenerateClientConfig ClaudeCode` を実行する(**引数の `ClaudeCode` が必要**。付けないと使い方の表示だけで何も作られない)
  - プラグインを有効にした直後の初回起動は、シェーダーの作成で数分〜十数分かかる
- [x] MCP サーバーを起動する(2026-12-06 済み)
  - サーバーは既定では起動しない。手で起動するときはコンソールで `ModelContextProtocol.StartServer`
  - このプロジェクトでは `Content/Python/init_unreal.py` がエディタ起動のたびに自動で実行するので、操作はいらない
  - 起動するとログに `Starting MCP server on port 8000` と出て、`http://127.0.0.1:8000/mcp` で待ち受ける
- [x] Claude Code を再起動する(起動時に `.mcp.json` を読むため)。`/mcp` で `unreal-mcp` が「connected」になっていることを確かめる
  - 再起動時の承認で許可しないと、`.claude/settings.local.json` の `disabledMcpjsonServers` に入ってつながらない。そのときは `/mcp` で有効にするか、`enabledMcpjsonServers` に移して再起動する
- [ ] Claude Code が Unreal MCP を使うあいだは、エディタを開いたままにする
- [x] Blender に公式の MCP サーバーを入れて接続する(2026-12-06。Blender 5.3。アドオンは古い版なので、`uvx mcp-for-blender install-addon` で更新し、Blender でアドオンを入れ直す)
- [x] 接続確認として、Claude に UE で立方体を1つ置かせ、Blender で立方体を1つ作らせる(2026-12-06)

クラウド(claude.ai/code やスマホ)の Claude Code ではエディタを操作できない。そのときは C++ のコードと手順書を受け取って、自分でビルドして試す。

## 困ったとき(実際に起きたこと)

| 症状 | 原因 | 対処 |
| --- | --- | --- |
| テンプレートを選んだのにコンテンツが空で、手が出ない | UE に「テンプレートと機能パック」が入っていない | 手順2の4で入れてから、プロジェクトを作り直す。あとから「機能を追加」で入れると失敗する |
| 「VR プレビュー」が灰色で選べない | エディタ起動時に VR ランタイムが見つからなかった | Pimax Play を先に起動してからエディタを開く。RivaTuner などのツールを終了する |
| VR プレビューで「GPU がクラッシュしているか、D3D デバイスが削除されています」と出て落ちる | DirectX 12 と、描画に割り込むツール(OpenKneeboard など)の衝突 | OpenKneeboard をオフにする。それでも落ちるときは Default RHI を DirectX 11 にする |
| VR プレビュー中に突然落ちる | エディタを開いたまま OpenXR ランタイムを切り替えた、または使用中のランタイムを終了した | ランタイムを切り替えるときは、先にエディタを閉じる |
| 最初の VR プレビューがカクカクする | 裏でシェーダーを作っている(初回は数百個、数分かかる) | 右下のシェーダーのコンパイルが終わるまで待つ |
| Visual Studio のインストールで「UnrealEngineV1 をインストールできませんでした」 | 「Unreal Engine インストーラー」が Launcher を入れ直そうとした | その項目を外して「変更」で入れ直す |

ログは `D:\Projects\ProvingNight\Saved\Logs\ProvingNight.log`。起動時の行 `Initialized OpenXR on ...` でランタイム、`Using Default RHI: ...` で描画 API を確かめられる。
