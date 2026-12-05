# 配布用パッケージの作り方(設計書 13章)

## 1. 版番号を上げる

`Config/DefaultGame.ini` の `ProjectVersion` を上げる(例: `0.1.0` → `0.1.1`)。タイトルの正面の板に `v0.1.1` と出る。

## 2. パッケージを作る

エディタを閉じてから、次を実行する(初回はシェーダーの作成で30分以上かかる)。

```bat
"D:\Epic Games\UE_5.8\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun ^
  -project="D:\Projects\ProvingNight\ProvingNight.uproject" ^
  -noP4 -platform=Win64 -clientconfig=Shipping ^
  -build -cook -stage -pak -archive -prereqs -nodebuginfo ^
  -archivedirectory="D:\Projects\ProvingNight\Saved\Packages"
```

エディタの「プラットフォーム」→「Windows」→「プロジェクトをパッケージ化」でもよい(設定は `DefaultGame.ini` に入っている: Shipping、ランタイムの同梱、デバッグ用ファイルなし、射撃場と追跡戦のマップ)。

できあがりは `Saved/Packages/Windows/`。フォルダ名を `ProvingNight_v0.1.0` に変え、下の README.txt を入れて zip にする(ファイル名にも版番号を入れる)。

## 3. 公開前の確認(13章の表と同じ)

- [ ] 効果音、BGM、フォントが再配布できるライセンスか(今の音はすべてプログラムで合成したオリジナル。フォントはエンジン既定)
- [ ] Unreal Engine の利用規約で無料配布の条件を確認
- [ ] 開発用の機能が無効になっているか(自動テストの `-PNAutoTest` 系は Shipping ではコードごと外れる。コンソールは Shipping では開かない)
- [ ] 開発機以外のPCで起動するか
- [ ] 18章「公開前」の実機テスト

## 4. 同梱する README.txt(下書き)

```text
PROVING NIGHT  v0.1.0
=====================

定位置で迎え撃つ1人用の VR ガンシューティングです。無料で配布しています。

■ 動作環境
- Windows 10/11 64bit
- OpenXR ランタイム(Pimax OpenXR または SteamVR)
- 動作を確かめたのは Pimax 8K X(60Hz)と HTC Vive コントローラーだけです。他の機種は未確認です。
- 立って遊ぶ場合は 1.5m 四方の空きを用意してください。

■ 始め方
1. zip を展開し、ProvingNight.exe を起動します(VR ランタイムを先に起動しておきます)。
2. 初回は、手元の台の銃をグリップボタンで掴むとチュートリアルが始まります。
3. 2回目からは、銃を掴んで正面の「START」を撃つと始まります。

■ 操作(Vive コントローラー)
- 銃を掴む: グリップボタン(左右の手で1丁ずつ持てます。一度持つと放しません)
- 撃つ: トリガー
- マガジンを抜く: トラックパッドを押し込む
- 予備マガジン: 空いた手を腰に下ろしてトリガーを引き、銃の握りの下に近づける
- かんたんリロード: 弾切れの銃を横に倒してグリップボタン
- 両手持ち: 空いた手を銃に添えてトリガー
- ミサイル: 銃を持った手のメニューボタンを短く押す
- ポーズ: メニューボタンを1秒長押し

■ 設定
タイトルとリザルトのときに、左前に設定の板が出ます。各行の左右の丸を撃つと変わり、すぐ保存されます。
利き手、立位/座位、リロード方式(手動/簡易)、効果音とBGMの音量、振動のオンとオフを変えられます。
設定とハイスコアは %LOCALAPPDATA%\ProvingNight\Saved\SaveGames\ に保存されます。

■ 既知の不具合
- (公開前に記入)

■ 連絡先
- (配布場所が決まったら記入)

■ クレジット
- 制作: (名前)
- Unreal Engine を使用しています。
- 効果音と BGM はすべてオリジナルです。
```
