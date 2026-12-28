---
source: bafb44841f
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
各リリースには、Windows、macOS、Linux向けのビルドが[リリースページ](https://github.com/Ka1-S/LYNX-SHARE/releases)に用意されています。ファイルは、タグ付けされたソースからGitHub Actionsでビルドされ、SHA-256が `SHA256SUMS.txt` に載っています。[ダウンロード](/download/)ページから、最新のファイルにリンクしています。

## Windowsにインストールする

Windows 10または11、64ビット。

1. `LYNX-<version>-setup-x64.exe` をダウンロードします。
2. 実行します。現在のユーザー用にだけインストールされ、管理者権限は不要です。
3. 実行ファイルにはまだコード署名がないため、SmartScreenが警告を出すことがあります。`More info` を選び、続けて `Run anyway` を選びます。
4. スタートメニューか、デスクトップのショートカットからLYNX SHAREを起動します。

インストーラーは、LYNX SHAREを `.lynx` プロジェクトを開くプログラムとして登録します。`.flp` ファイルについては、FL Studioの既定の設定は変えずに、*プログラムから開く* の候補にLYNX SHAREを加えます。

ほかに2つの方法があります。

| 方法 | ファイルまたは場所 | 働き |
|---|---|---|
| ポータブルzip | `LYNX-<version>-windows-x64.zip` | 好きな場所に展開して、`LYNX.exe` を実行します。何もインストールされません。 |
| Microsoft Store | [StoreのLYNX SHARE](https://apps.microsoft.com/detail/9NQRFBFDCX6N) | Storeがインストールし、更新も続けます。 |

## macOSにインストールする

macOS 11 Big Sur以降。ユニバーサルの `LYNX-<version>-macos-universal.dmg` 1つで、IntelとApple siliconの両方に対応します。

1. `.dmg` を開いて、LYNX SHAREを *アプリケーション* にドラッグします。
2. このアプリはAppleによる公証を受けておらず、Developer IDの署名もないため、初回起動には余分な手順が必要です。*アプリケーション* のLYNX SHAREを右クリック（またはControlキーを押しながらクリック）し、*開く* を選び、もう一度 *開く* を選びます。
3. macOS 15 Sequoia以降では、一度開こうとしてから、*システム設定 › プライバシーとセキュリティ* へ進み、*このまま開く* をクリックします。

ターミナルを使う方法:

```
xattr -dr com.apple.quarantine /Applications/LYNX.app
```

初めて録音するときに、macOSがマイクへのアクセスを尋ねます。

## Linuxにインストールする

glibc 2.35以降のx86_64（Ubuntu 22.04以降、Debian 12以降、Fedora 36以降、最新のArchまたはManjaro）。LYNX SHAREにはX11またはXWaylandが必要です。オーディオはPipeWire、JACK、ALSAのいずれかを通り、そのために追加でインストールするものはありません。

AppImage（`LYNX-<version>-x86_64.AppImage`）:

```
chmod +x LYNX-*.AppImage
./LYNX-*.AppImage
```

ディストリビューションによっては、AppImageの実行にlibfuse2が必要です（Ubuntu 22.04では `libfuse2`、24.04では `libfuse2t64`、Archでは `fuse2`、Fedoraでは `fuse-libs`）。初回起動時にセットアップウィザードが、LYNX SHAREをアプリケーションメニューに加えるかどうか、`.lynx` ファイルをLYNX SHAREで開くようにするかどうかを尋ねます。あとから `オプション › 全般設定...` で切り替えられ、ターミナルから `./LYNX-*.AppImage --menu-entry on`（または `オフ`）でも切り替えられます。

libfuse2をインストールしたくない場合は、`LYNX-<version>-linux-x86_64.tar.gz` を使います。展開して `./install.sh` を実行してください。メニュー項目、アイコン、`.lynx` ファイルタイプとともに、`~/.local` の下に現在のユーザー用としてLYNX SHAREがインストールされます。

同じ `.tar.gz` から、ソースにある `resources/linux/com.lynx_share.LYNX.flatpak.yml` を使ってFlatpakをビルドできます（TheAifam5による提供）。まだFlathubにはないため、自分でビルドし、リリースごとにビルドし直します。PipeWire、またはPipeWire経由のJACKを使い、MIDIはALSAシーケンサー経由です。プラグインは、ホームフォルダーにあるものと、LinuxAudioのFlatpak拡張としてインストールされたものを見つけます。手順は[docs/LINUX.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/docs/LINUX.md#flatpak)にあります。

## 設定の保存場所

| システム | 設定フォルダー |
|---|---|
| Windows | `%APPDATA%\LYNX` |
| macOS | `~/Library/Application Support/LYNX` |
| Linux | `~/.config/LYNX`（または `$XDG_CONFIG_HOME` の下） |

このフォルダーには、オプション、選んだ言語（`language.txt`）、ショートカット（`keys.json`）、プラグインフォルダー（`plugin-folders.txt`）、スキャン済みプラグインの一覧（`plugins.xml`）が入っています。

## アップデート

起動時に、LYNX SHAREはGitHubに最新のバージョン番号を尋ねます。あなたに関する情報は何も送られません。新しいバージョンが出ると、バーに `LYNX SHARE <version> が利用できます` と表示され、`新機能` ボタンとアップデートのボタンが付きます。`ヘルプ › アップデートを確認...` で、いつでも確認できます。

| ビルド | 更新の方法 |
|---|---|
| Windowsのインストーラー | `アップデート` が新しいインストーラーをダウンロードし、未保存の変更について尋ねたあと、インストールして再起動する |
| Windowsのポータブルzip | 0.1.36から、`アップデート` が新しいバージョンをダウンロードし、未保存の変更を確認し、フォルダー内のプログラムのファイルを置き換えて再起動する |
| macOS | `アップデート` が新しいバージョンをダウンロードし、未保存の変更を確認し、アプリを置き換えて再起動する |
| Linux AppImage | `アップデート` がAppImageファイルをその場で更新する。Gear LeverやAppImageUpdateでも、外部から同じことができる |
| Linux `.tar.gz` | `ダウンロード...` でダウンロードページを開く |
| Microsoft Store | Storeが更新する。このビルドには独自の更新確認がない |

確認をオフにするには、`オプション › 全般設定...` を開いて、`アップデートを自動で確認` のチェックを外します。

## デスクトップから開けるファイル

ファイルマネージャーでファイルをダブルクリックすると、システムがそのタイプをLYNX SHAREで開くと知っている場合、LYNX SHAREがそのファイルとともに起動します。何が登録されるかは、インストールの方法によります。

| システムとインストール | ダブルクリックでLYNX SHAREで開く | 「プログラムから開く」の候補だけ |
|---|---|---|
| Windowsのインストーラー | `.lynx`、そして `.lynxpack`（セッションパッケージ） | `.flp`。インストーラーの `Offer LYNX SHARE in "Open with" for FL Studio projects (.flp)` にチェックを入れたままにした場合 |
| Windowsのポータブルzip | `.lynx` と `.lynxpack`。LYNX SHAREを初めて起動したときに、現在のユーザー用に登録されます | なし |
| Microsoft Store | `.lynx`、`.flp`、`.mid`、`.midi`。パッケージが宣言しています | なし |
| macOSの `.dmg` | `.lynx`、`.flp`、`.mid` が宣言されているので、FinderがこれらにLYNX SHAREを提案します | |
| Linuxの `.tar.gz` とAppImageのメニュー項目 | `.lynx` | |

補足:

- `.flp` の既定のプログラムは、FL Studioのままです。Windowsでこれを変えるには、システムの *プログラムから開く* の選択を使います。
- LYNX SHAREが開けるほかのタイプ（`.als`、`.flm`、`.dawproject`、`.band`、`.blx`、`.zip`、`.mid` のプロジェクト、トラッカーモジュール）は、`ファイル › 開く...` で開くか、ウィンドウにドラッグして開きます。LYNX SHAREはこれらをシステムに登録しません。システムで手動で設定した場合は、そのファイルを指定して起動されたときに、LYNX SHAREがそれを開きます。
- WindowsとLinuxでは、LYNX SHAREがすでに動いているときにダブルクリックすると、そのファイルとともに別のLYNX SHAREウィンドウが起動します。macOSでは、ファイルはすでに開いているウィンドウに送られます。[複数のプロジェクトを同時に](/wiki/multi-window/)を参照してください。
- Linuxでは、`.tar.gz` の `install.sh` と `LYNX --menu-entry on`（AppImage）が、`.lynx` タイプとメニュー項目を登録します。自分でビルドしたFlatpakも同じタイプを使います。
- ブラウザー内のサンプルやプロジェクトのダブルクリックは、別のことです。[ブラウザー](/wiki/browser/)を参照してください。

## 削除する

- Windowsのインストーラー版: Windowsの *アプリと機能* の一覧からLYNX SHAREをアンインストールします。
- ポータブルzip: 展開したフォルダーを削除します。
- Linux `.tar.gz`: `./install.sh --uninstall` を実行します。

## 知っておくと便利なこと

- Windowsのビルドは、プロジェクトのコード署名の申請が承認されるまで、署名がありません。macOSのアプリには、アドホック署名しかありません。Linuxのパッケージは署名されていません。
- ダウンロードを検証するには、そのSHA-256を、リリースページの `SHA256SUMS.txt` の該当行と比べてください。
- インストーラー、zip、`.dmg`、`.tar.gz` には、デモプロジェクトの `Demo.lynx` が入っています。
- アップデートバーを閉じるボタンで閉じると、そのバージョンはスキップされます。

## 関連ページ

- [はじめに](/wiki/getting-started/)
- [オーディオの設定](/wiki/audio-setup/)
- [トラブルシューティング](/wiki/troubleshooting/)
- [ダウンロード](/download/)
- [アップデート](/updates/)
- [アップデート、チャンネル、前のバージョンへ戻す](/wiki/updates/)
- [プライバシーとオフラインモード](/wiki/privacy-offline/)
