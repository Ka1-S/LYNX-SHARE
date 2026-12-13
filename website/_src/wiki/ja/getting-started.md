---
source: a82c560f81
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
LYNX SHAREは、Windows、macOS、Linuxで使える無料のオープンソースDAWで、1つのプログラムに3つのレイアウトがあります。既定はFL Studioのワークフローです。チャンネルラックとピアノロールでパターンを打ち込み、プレイリストでアレンジし、ミキサーでミックスします。クリップ起動レイアウトは、Ableton Live風にグリッドからクリップとシーンを起動し、シンプルレイアウトは、BandLabの親しみやすい1ウィンドウのスタイルにFL Studio Mobileの作り方を組み合わせています。`表示 › レイアウトスタイル` でいつでも切り替えられます。FL Studioのプロジェクト (`.flp`)、Ableton Liveのセット (`.als`)、FL Studio Mobileのプロジェクト (`.flm`)、DAWprojectファイル、GarageBandとBandLabのプロジェクト、トラッカーモジュールを開け、`.flp`、`.als`、`.dawproject`、`.flm` に書き出し、独自の `.lynx` 形式で保存します。

ベータ版です。バグがあることを前提に、こまめに保存してください。

## 起動するまで

1. 下の表で、お使いのシステムが対応していることを確認します。
2. ダウンロードしてインストールします。各システムの手順は[インストール](/wiki/install/)にあります。
3. 起動します。ウェルカムカードで、どこから来たかを尋ね、合ったレイアウトをワンクリックで開きます。言語の設定、サウンドのテスト、更新を確認するかどうかの質問も行い、その間にプラグインフォルダーがバックグラウンドでスキャンされます。`その他の設定（オーディオドライバー、プラグインフォルダー）...` でセットアップウィザードの全体を開けます。`オプション › セットアップウィザード (言語、オーディオ、プラグインフォルダー)...` からも開けます。
4. 音が出ないときは、[オーディオの設定](/wiki/audio-setup/)へ進んでください。
5. [ウィンドウの紹介](/wiki/tour/)を読んでから、[最初の1曲](/wiki/first-song/)を作ります。

## 必要なもの

| システム | 要件 |
|---|---|
| Windows | Windows 10または11、64ビット |
| macOS | macOS 11 Big Sur以降、Intel版またはApple silicon版 |
| Linux | glibc 2.35以降のx86_64またはarm64 (Ubuntu 22.04以降、Debian 12以降、Fedora 36以降、最新のArchまたはManjaro。arm64は64ビットOSのRaspberry Pi 4または5でも動作)、X11またはXWayland |

オーディオインターフェースは必要ありません。LYNX SHAREは、システムがすでに使っているサウンドデバイスで再生します。FL Studioも必要ありません。同じコンピューターにFL Studioがインストールされていれば、LYNX SHAREはそのサンプルを見つけ、`.flp` プロジェクトにも同じプラグインファイルを使います。

サードパーティのプラグインは任意です。LYNX SHAREには独自のインストゥルメントとエフェクトがあり、[カタログ](/instruments-and-effects/)に載っています。

## 作業を保存する

`Ctrl+S` で保存、`Ctrl+Shift+S` で名前を付けて保存、`Ctrl+Alt+S` で新しいバージョンの保存 (Song_2、Song_3 と続く) です。パターンレイアウトでは、FL Studioと同じく `Ctrl+N` でも新しいバージョンを保存します。自動保存もあり、`ファイル › 自動保存フォルダーを開く` と `ファイル › 最新のバックアップに戻す...` から利用できます。

`ファイル › テンプレートから新規作成` には、4つの出発点があります。空、ベーシックビート、808入りのトラップ、ハウスです。

## デモプロジェクト

Windowsのインストーラーとzip、macOSの `.dmg`、Linuxの `.tar.gz` には、デモプロジェクトの `Demo.lynx` が入っています。`ファイル › 開く...` (`Ctrl+O`) で開きます。Windowsでは、インストール先のフォルダーの `LYNX.exe` の隣にあります。

ターミナルから生成することもできます。[コマンドライン](/wiki/command-line/)を参照してください。

```
LYNX.exe --showcase out.lynx
```

## 次に読むもの

| やりたいこと | 読むページ |
|---|---|
| レイアウトを選ぶ | [レイアウト](/wiki/layouts/)、[シンプルレイアウト](/wiki/simple-layout/) |
| 各ウィンドウを知る | [チャンネルラック](/wiki/channel-rack/)、[ピアノロール](/wiki/piano-roll/)、[プレイリスト](/wiki/playlist/)、[ミキサー](/wiki/mixer/)、[ブラウザー](/wiki/browser/) |
| ほかのプログラムのプロジェクトを開く | [FL Studioから移る方へ](/wiki/coming-from-fl-studio/)、[Ableton Liveから移る方へ](/wiki/coming-from-ableton/) |
| 手持ちのVST、CLAP、LV2、AUプラグインを使う | [プラグイン](/wiki/plugins/) |
| キーを調べる | [ショートカット](/wiki/shortcuts/) |
| 問題を解決する | [トラブルシューティング](/wiki/troubleshooting/)と[FAQ](/faq/) |

## 知っておくと便利なこと

- プログラムのファイル名は、Windowsでは `LYNX.exe`、macOSとLinuxでは `LYNX` です。設定フォルダーの名前も `LYNX` です。
- WindowsとmacOSでは、初回起動時にシステムの警告が出ることがあります。Windows版にはまだコード署名がなく、macOS版は公証されていないためです。何をクリックするかは[インストール](/wiki/install/)で説明しています。
- LYNX SHAREが対応していない言語のシステムでは、インターフェースは初期設定で英語になります。`オプション › 全般設定...` で変更できます。新しい言語は、再起動後に反映されます。
- FL Studioプロジェクトの中のFLEXパックは暗号化されていて、開くことはありません。そのチャンネルには、プリセット名から選ばれたシンセのパッチが付きます。

## 関連ページ

- [インストール](/wiki/install/)
- [オーディオの設定](/wiki/audio-setup/)
- [ウィンドウの紹介](/wiki/tour/)
- [最初の1曲](/wiki/first-song/)
- [ダウンロード](/download/)
- [デモ曲と内蔵コンテンツ](/wiki/demo-content/)
- [パフォーマンスのヒント](/wiki/performance-tips/)
