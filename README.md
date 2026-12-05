# PROVING NIGHT(vrgame6)

定位置で迎え撃つ1人用の VR ガンシューティング。サイバーパンクな近未来の射撃試験場で、標的とドローンを撃つ。

- エンジン: Unreal Engine 5.8 以降(VR テンプレート、C++ + Blueprint)
- VR: OpenXR(SteamVR)/ Pimax 8K X(60Hz)/ HTC Vive コントローラー
- 目標: 常時 60fps

## 文書

- [設計書](docs/design.md) — 仕様のすべて
- [環境構築の手順](docs/setup.md)
- [Claude Code 向けガイド](CLAUDE.md)

## 状態

プロトタイプ(設計書 9章)とコアループの一部まで実装済み。ステージ1の3シーン(固定ターゲットとドローン)を、開始からクリアまたはゲームオーバーまで遊べる。実機(HMD)での確認はまだ。

## 遊び方

エディタでプロジェクトを開くと射撃場 `L_ProvingRange` が開く。「VR プレビュー」で始める。

| 操作 | Vive コントローラー | 画面で試すとき(HMD なし) |
| --- | --- | --- |
| 銃を掴む・放す | 右手のグリップ | G キーか右クリック |
| 射撃 | 右手のトリガー | 左クリックかスペース |
| マガジン排出 | 右手のトラックパッド押し込み | E キー |
| 予備マガジンを掴む | 左手を腰に下ろしてトリガー(引いている間だけ持つ)。銃の握りの下に近づけると入る | F キー |
| 一発でリロード | — | R キー |
| 両手持ち | 左手を銃の握りの下に添えてトリガー | — |
| ポーズ | メニューボタン | P キー |
| 見回す | 頭を動かす | マウス |

手元の台の銃を掴むとカウントダウンが始まる。結果が出たら、正面の「SHOOT TO RETRY」を撃つと最初からやり直せる。

## 開発用

- 射撃場・Data Asset・Blueprint は `Scripts/build_prototype_content.py` で作り直せる(エディタの「ツール」→「Python スクリプトを実行」か、起動オプション `-ExecutePythonScript=`)
- HMD なしの自動確認: `UnrealEditor.exe ProvingNight.uproject -game -nohmd -PNAutoTest`(自動で銃を掴んで敵を撃つ)。`-PNAutoTestPassive` を足すと撃たずに被弾を確かめ、途中の画面を `Saved/Screenshots` に撮る
