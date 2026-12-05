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

ステージ1(3シーンとボス戦)を、チュートリアルからステージクリアまで通しで遊べる(版 0.1.0)。敵は固定ターゲット、ドローン、タレット、青い標的、武器箱(サブマシンガン・ショットガン)、ボスの大型ドローン。設定とハイスコアは保存される。素材はすべて仮(箱を組んだモデル、合成した音)。HMD なしの画面では自動で通しを確認済みで、実機(VR)での確認はまだ。

## 遊び方

エディタでプロジェクトを開くと射撃場 `L_ProvingRange` が開く。「VR プレビュー」で始める。

| 操作 | Vive コントローラー | 画面で試すとき(HMD なし) |
| --- | --- | --- |
| 銃を掴む(放さない) | 右手のグリップ | G キーか右クリック |
| 二丁拳銃(もう1丁を掴む) | 左手のグリップ。左右のトリガーでそれぞれの銃を撃つ | — |
| かんたんリロード | 弾切れの銃を横に倒して、その手のグリップ | — |
| 射撃 | 右手のトリガー | 左クリックかスペース |
| マガジン排出 | 右手のトラックパッド押し込み | E キー |
| 予備マガジンを掴む | 左手を腰に下ろしてトリガー(引いている間だけ持つ)。銃の握りの下に近づけると入る | F キー |
| 一発でリロード | — | R キー |
| 両手持ち | 左手を銃の握りの下に添えてトリガー | — |
| ミサイル(6発が広がって飛ぶ。8秒で再装填) | 銃を持った手のメニューボタンを短く押す | M キー |
| ポーズ | メニューボタンを1秒長押し | P キー |
| 見回す | 頭を動かす | マウス |

初めて遊ぶときは、手元の台の銃を掴むとチュートリアル(設計書 16章)が始まり、終わるとそのままステージ1へ進む。2回目からは、銃を掴んで正面の「START」を撃つと始まり、右の「TUTORIAL」でチュートリアルをやり直せる。結果が出たら「RETRY」で最初から、「TITLE」でタイトルへ戻る。

タイトルとリザルトでは、左前に設定とハイスコアの板が出る。各行の左右の丸(< >)を撃つと値が変わり、すぐ保存される。

| 設定 | 選択肢 |
| --- | --- |
| HAND | 利き手(体力表示を反対の手首に出す) |
| POSTURE | 立位 / 座位(座位は目の高さを 45cm 持ち上げる) |
| RELOAD | 手動 / 簡易(弾の減った銃を腰に下げると自動で装填) |
| SOUND FX / MUSIC | 効果音と BGM の音量(0〜100、10 ずつ) |
| VIBRATION | 振動のオンとオフ |

設定とハイスコアは `%LOCALAPPDATA%/ProvingNight/Saved/SaveGames/ProvingNight.sav`(エディタでは `Saved/SaveGames/`)に保存される。消すと初期状態(チュートリアル未完了)に戻る。

### テストステージ「追跡戦」(設計書 23章)

走るワゴン車の荷台から、追ってくる追跡車とドローンを撃つ。カウントダウン中かリザルトのときに、射撃場の左前にある「SHOOT: CHASE TEST」の的を撃つと移る(エディタで `L_ChaseTest` を開いてもよい)。戻るときは右前の「BACK TO RANGE」の的を撃つ。景色が流れるだけでカメラは動かさないが、酔うときは `PN_Scenery` の Speed を下げる(0 で止まる)。

## 開発用

- アセットはスクリプトで作り直せる。エディタの「ツール」→「Python スクリプトを実行」か、起動オプション `-ExecutePythonScript=` で、次の順に1つずつ実行する(1回の起動で続けて実行すると落ちることがある)
  1. `Scripts/build_prototype_content.py`(射撃場、Data Asset、Blueprint。最後に `build_range_dressing.py` も呼ぶ)
  2. `Scripts/import_handgun_model.py`(ハンドガンの仮組みモデル)
  3. `Scripts/import_placeholder_sounds.py`(仮の効果音と BGM)
  4. `Scripts/setup_dual_pistols.py`(二丁拳銃のもう1丁)
  5. `Scripts/setup_special_weapons.py`(サブマシンガンとショットガン)
  6. `Scripts/build_chase_stage.py`(テストステージ「追跡戦」)
  7. `Scripts/setup_menus_and_effects.py`(設定の板、チュートリアル、被弾の赤い縁、音量、シーンの色合い)
- HMD なしの自動確認: `UnrealEditor.exe ProvingNight.uproject -game -nohmd -PNAutoTest`(自動で銃を掴んで敵を撃つ。設定とハイスコアは保存しない)。足せるオプション:
  - `-PNAutoTestPassive` 撃たずに被弾を確かめ、途中の画面を `Saved/Screenshots` に撮る
  - `-PNAutoTestGod` 被弾しても体力が減らない
  - `-PNAutoTestTutorial` チュートリアルから通す
  - `-PNAutoTestMenu` タイトルで設定の板のボタンを撃ってから START を撃つ
  - `-PNAutoTestScene=番号` / `-PNAutoTestBoss` そのシーン / ボス戦から始める
  - `-PNAutoTestShotEvery=秒` 一定の間隔で画面を撮る
- 配布用のパッケージ: 設計書 13章と `docs/release.md`
