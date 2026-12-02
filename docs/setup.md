# 環境構築の手順(Windows)

設計書 20章「環境構築チェックリスト」を、この PC 向けに具体的にした手順。上から順に進める。
**C ドライブの空きが少ないので、インストール先は必ず D ドライブを選ぶ。**

## 0. 事前の確認

- [ ] D ドライブの空きが **150GB 以上**あること(UE 本体 約60〜80GB、Visual Studio 約20GB、プロジェクトとキャッシュで数十GB)
- [ ] C ドライブの空きが **20GB 以上**あること(Visual Studio の共通部品と Windows の一時ファイルは、どうしても C に入る)
  - 足りなければ、ディスクのクリーンアップ、ダウンロードフォルダの整理、使わないアプリの削除で空ける

## 1. VR 機器(設計書 20章)

- [ ] Pimax のクライアントソフトで 8K X を **60Hz のネイティブモード**、視野角 Normal、描画品質 1.0 にする
- [ ] SteamVR の設定 → OpenXR →「既定の OpenXR ランタイム」を SteamVR にする
- [ ] SteamVR 上で Vive コントローラーのトラッキングとボタン入力を確かめる(vrgame3 で動いていれば済み)

## 2. Unreal Engine を入れる

1. Epic Games Launcher を入れる(Epic のアカウントが必要。無料)
2. Launcher の左の「Unreal Engine」→ 上の「ライブラリ」→「エンジンバージョン」の「+」
3. 一覧で **最新の 5.x の安定版**(5.8 以降)を選ぶ。`Preview` と付いたものは選ばない
4. 「インストール」を押し、場所を **`D:\Epic Games`** に変える
5. 「オプション」で次のチェックを外すと容量を節約できる(後から足せる)
   - ターゲットプラットフォームの Android、iOS、Linux
   - 「エディタのデバッグ用シンボル」(数十GB ある)

## 3. Visual Studio 2022 を入れる(C++ のビルドに必要)

1. 「Visual Studio 2022 Community」(無料)のインストーラーを入れる
2. 「ワークロード」で **「C++ によるゲーム開発」** にチェック。右の詳細で「Unreal Engine インストーラー」と「Unreal Engine 用 IDE サポート」にもチェック
3. 上の「インストールの場所」タブで、Visual Studio IDE とダウンロードキャッシュを **D ドライブ** に変える
4. インストールする

## 4. キャッシュの置き場所を D にする

UE は変換済みのデータ(Derived Data Cache)を既定で C ドライブのユーザーフォルダにため、数十GB になることがある。

- [ ] エディタ起動後、「編集」→「エディタの環境設定」→ 検索欄に `Derived Data` / `Zen` と入れ、キャッシュの保存先を `D:\UE\DDC` などに変えられるか確かめる
  - 項目名は UE のバージョンで変わる。見つからないときは画面のスクリーンショットを Claude に送る

## 5. プロジェクトを作る

1. Launcher から UE を起動する
2. 「ゲーム」→ **「バーチャルリアリティ(Virtual Reality)」** テンプレートを選ぶ
3. 右側の設定
   - プロジェクトの種類: **C++**
   - ターゲットプラットフォーム: デスクトップ
   - スターターコンテンツ: なし
   - プロジェクトの場所: `D:\Projects`
   - プロジェクト名: **`ProvingNight`**
4. 「作成」を押す。Visual Studio のプロジェクトが作られ、エディタが開く(初回は数十分かかる)
5. 「VR プレビュー」で起動し、8K X に映って両手が動くことを確かめる

## 6. プロジェクト設定(設計書 8章)

「編集」→「プロジェクト設定」で次のとおりにする。変えるとエディタの再起動を求められる。

| 場所 | 項目 | 値 |
| --- | --- | --- |
| エンジン → レンダリング → Forward Renderer | Forward Shading | オン |
| エンジン → レンダリング → Default Settings | Anti-Aliasing Method | MSAA |
| エンジン → レンダリング → VR | Instanced Stereo | オン |
| エンジン → レンダリング → Global Illumination | Dynamic Global Illumination Method | None(Lumen を使わない) |
| エンジン → レンダリング → Reflections | Reflection Method | None(Reflection Capture を使う) |
| エンジン → レンダリング → Default Settings | Motion Blur | オフ |
| エンジン → レンダリング → Nanite | Nanite | オフ(使えない設定は見つからなくてもよい) |

MSAA のサンプル数(4x)は、「エンジン → レンダリング → Default Settings」の MSAA Count。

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
git commit -m "VRテンプレートから ProvingNight プロジェクトを作成"
git push -u origin main
```

- `git pull` で、このリポジトリの `CLAUDE.md`、`docs/`、`.gitignore`、`.gitattributes` がプロジェクトのフォルダに入る
- `.gitignore` により `Binaries/` `Intermediate/` `Saved/` `DerivedDataCache/` は上がらない
- `.uasset` などは LFS で上がる。GitHub の LFS には無料枠の上限があるので、容量が増えたら確認する

## 8. Blender(設計書 10章)

- [ ] Blender を入れる(場所は D ドライブ)
- [ ] 1m の立方体を FBX で書き出し、UE で 100 単位の大きさになることを確かめ、書き出し設定をプリセットに保存する

## 9. AI の接続(設計書 6章。PC で Claude Code を使うときだけ)

- [ ] PC に Claude Code を入れ、`D:\Projects\ProvingNight` で起動する
- [ ] UE の「編集」→「プラグイン」で「Unreal MCP」と「All Toolsets」を有効にし、エディタを再起動する
- [ ] エディタのコンソールで `ModelContextProtocol.GenerateClientConfig` を実行し、`.mcp.json` を作る(Git には上げない)
- [ ] Blender に公式の MCP サーバーを入れて接続する
- [ ] 接続確認として、Claude に UE で立方体を1つ置かせ、Blender で立方体を1つ作らせる

クラウド(claude.ai/code やスマホ)の Claude Code ではエディタを操作できない。そのときは C++ のコードと手順書を受け取って、自分でビルドして試す。
