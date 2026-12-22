---
source: 619d0ae31a
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![クリップ起動レイアウト: プレイリストの横にシーン付きのクリップグリッドがある](/assets/img/cliplaunch.webp)

LYNX SHAREは、パターンレイアウトで起動します。チャンネルラック、パターン、プレイリストという構成です。クリップ起動レイアウトは任意で使えるもので、プレイリストの横にシーン付きのクリップグリッドが加わります。LYNX SHAREは `.als` セットを読み書きできます。Abletonとは無関係です。

このページはBitwig Studioのユーザーにも向けています。クリップグリッドは同じように動き、BitwigのDAWprojectファイル (`.dawproject`) は `ファイル › 開く...` で開け、`ファイル › エクスポート › DAWproject (.dawproject)...` で書き出せます。

## 最初の一歩

1. **レイアウトを選びます。** LYNX SHAREを初めて起動すると、ウェルカムカードが、どのプログラムから来たかを尋ねます。`Ableton Live または Bitwig` をクリックすると、クリップ起動レイアウトが開きます。あとで、`表示 › レイアウト › クリップ起動 (Ableton Live)` を選ぶと、いつでも切り替えられます。
2. **スロットを埋めます。** ブラウザーからサンプルかパターンをスロットにドラッグするか、空のスロットを右クリックして `ここにパターンを置く` を選びます。
3. **起動します。** クリップの左にある三角をクリックするか、`シーン` 列にあるシーンの三角をクリックして、その行全体を起動します。または、お持ちの `.als` セットを開きます (下を参照)。

Liveとの違い:

- プレイリストがアレンジメントで、そのトラックがグリッドの列にあたります。クリップを起動したトラックは、`プレイリストに戻る` を押すまでグリッドに残ります。
- グリッドの外では、キーはFL Studioに従います。`Ctrl+Z` は1ステップ元に戻し、もう一度押すとやり直します。
- Live標準のデバイスのうち、変換されるのは一部だけです (知っておくと便利なことを参照)。サードパーティのプラグインは、状態ごと読み込まれます。
- パターンレイアウト、つまりチャンネルラックとパターンを使うFL Studio流の作業方法も、同じプロジェクトで使えます。

## Liveのセットを開く

1. `ファイル › 開く...` (`Ctrl+O`) を選んで、`.als` を指定します。Live 11とLive 12で保存したセットを読み込めます。
2. クリップグリッドで作業するには、`表示 › レイアウト › クリップ起動 (Ableton Live)` を選びます。セットのセッションクリップとシーンは、ここに入ります。
3. プレイリストのタイトルバーにある `Grid / Both / Song` スイッチで、グリッド、プレイリスト、またはその両方を表示します。
4. `ファイル › 保存` を選びます。`.lynx` ファイルの保存先を尋ねられます。元の `.als` は変更されません。

元に戻すには、`表示 › レイアウト › パターン (FL Studio)` を選びます。同じ選択は `オプション › 全般設定...` にもあります。パターンとチャンネルラックは、どちらのレイアウトでも使えます。

## 対応表

| Liveでは | LYNX SHAREでは |
|---|---|
| セッションビュー | クリップ起動レイアウトのクリップグリッド |
| アレンジメントビュー | プレイリスト |
| トラック | プレイリストのトラック。クリップグリッドの列にあたる |
| シーン | シーン。クリップグリッドの行にあたる。シーンは、起動時にテンポを設定できる |
| 起動クオンタイズ | `グローバル`、`なし`、8小節から1小節まで、または1/2から1/32までの音価。必要ならクリップごとに設定できる |
| 起動モード | `トリガー`、`ゲート`、`トグル`、`リピート` |
| フォローアクション | アクションAとアクションB。それぞれに確率を設定できる |
| クリップ停止ボタン | 空のスロットに停止ボタンを付けられる |
| アレンジメントに戻る | `プレイリストに戻る` |
| ワープモード | クリップ起動レイアウトのクリップビューにある `拍`、`トーン`、`テクスチャ`、`Re-Pitch`、`コンプレックス`、`Complex Pro`。[ストレッチとワープのモード](/wiki/stretch-and-warp-modes/)を参照 |
| Simpler、Sampler、ドラムラック | LYNX SHAREのサンプラー |
| `.als` セット | `.lynx` プロジェクトファイル |

## クリップグリッド

スロットには、パターンクリップかオーディオクリップが入ります。

- 1つのトラックが同時に再生できるクリップは1つです。起動したクリップが、再生中のクリップに取って代わります。
- 起動は、起動クオンタイズの次のステップまで待ちます。
- `レガート` は、置き換えられたクリップが到達していた位置から、新しいクリップを始めます。`ループ` はクリップごとの設定です。
- シーンは、挿入、削除、名前の変更ができます。
- クリップを起動したトラックは、`プレイリストに戻る` を押すまで、プレイリストでは無音のままです。トランスポートが止まったときにトラックを戻すオプションもあります。

フォローアクションは、クリップの一定の小節数または周回数のあとに実行されます。アクションは `アクションなし`、`停止`、`再度再生`、`前`、`次へ`、`最初`、`最後`、`任意`、`その他` です。スイッチ1つで、グリッド全体のフォローアクションをオンまたはオフにできます。

Liveと同じく、複数のクリップを選択してそのメニューで `フォローアクションチェーンを作成` (`Ctrl+Shift+Enter`) を選ぶと、各クリップが1回再生されて次のクリップへ進み、最後のクリップは最初に戻ります。クリップ起動レイアウトのグリッドやプレイリストにドロップしたオーディオは、プロジェクトのテンポにワープされます (LYNX extrasの `クリップ起動レイアウトでドロップしたオーディオがテンポに追従`)。

## .alsから読み込まれるもの

- MIDI、オーディオ、グループ、リターンの各トラック、テンポ、拍子、ロケーター、ループ、ミキサー設定 (ボリューム、パン、ミュート、ソロ、センド) とそのオートメーション。
- VST2とVST3のプラグインと、その状態。同じプラグインがインストールされている場合に限ります。[サードパーティのプラグイン](/wiki/plugins/)を参照してください。
- セッションクリップとシーンは、起動モード、クオンタイズ、レガート、ループ、フォローアクション、停止ボタンとともに、クリップグリッドに入ります。代わりにプレイリストに、シーンごとに1つのセクションとして配置したいときは、`オプション › 全般設定...` の `Live セットのセッションクリップ` を変更します。
- MIDIクリップのエンベロープ (Liveのクリップオートメーション) は、クリップのパターンのイベントレーンとして入ります。変換されないデバイスのエンベロープはレポートに一覧で載ります。
- クリップの境界の外にあるノート。1回だけ再生されるクリップはそれを保持するので、境界を動かしたときやセットをもう一度エクスポートしたときに戻ってきます。
- ワープマーカー。

## .alsをエクスポートする

1. `ファイル › エクスポート › Ableton Live セット (.als)...` を選びます。
2. `保存先のバージョン` で、`Live 12` か `Live 11（Live 12 でも開けます）` を選びます。
3. `サンプル` では、セットのプロジェクトフォルダーにコピーするか、今ある場所を参照するかを選びます。
4. フォルダーを選びます。セットは `<name> Project/<name>.als` として保存されます。

| 書き出されるもの | 書き出されないもの |
|---|---|
| チャンネルごとのMIDIトラック。ノートはMIDIクリップになる | LYNX SHARE独自のインストゥルメントとエフェクト。ただしHelixはWavetableになる。そのトラックとノートは残る |
| ストレッチ、トランスポーズ、ゲイン、フェード、ワープモードを含むオーディオトラック | エフェクトのパラメーターのオートメーション |
| グループ、リターン、センド | インサートからインサートへのルート |
| 状態を含むVST2とVST3のプラグイン | |
| マーカーと、ボリューム、パン、テンポのオートメーション | |
| トラックのボリューム、パン、センドのMIDIクリップエンベロープ | |
| クリップグリッド。セッションクリップとシーンになる。ラックとDrum Rackも | |

エクスポートのあとに出るレポートに、省かれたものが一覧で載ります。

## Liveのデバイスは何になるか

`.als` セットを開くと、Liveの各デバイスは、この表で調べられます。表に書かれているものは、デバイスの設定とオートメーションも引き継がれます。省かれたものは、インポートレポートに一覧で載ります。

| Liveのデバイス | LYNX SHAREでは |
|---|---|
| Simpler、Sampler | Samplerチャンネル。ゾーン、エンベロープ、フィルター、ループも引き継がれる |
| Drum Rack、Instrument Rack、Audio Effect Rack | Drum Rack、Instrument Rack、Audio Effect Rack。チェーンとマクロも引き継がれる |
| Operator | Tetra |
| Wavetable | Helix |
| Meld | Braid |
| Drift | 内蔵のSynth |
| EQ Eight | Facet EQ |
| EQ Three | Prism Multiband (3バンド) |
| Channel EQ | EQ |
| Utility | Utility |
| Delay、Echo | Echoform |
| Grain Delay | PitchモードのEchoform |
| Reverb | Atrium |
| Hybrid Reverb | Atrium (ShimmerにはHalo)、Fruity Convolver、Facet EQ、Utilityで組んだAudio Effect Rack |
| Compressor | Crest Compressor (ExpandモードではSentry Gate) |
| Glue Compressor | BusスタイルのCrest Compressor |
| Multiband Dynamics | Prism Multiband |
| Limiter | Apex Limiter |
| Gate | Sentry Gate |
| Saturator | Ember Saturator |
| Overdrive | Distortion |
| Amp | Fret Channel (近似) |
| Cabinet | Facet EQ (近似) |
| Pedal, Dynamic Tube | Ember Saturator (近似) |
| Drum Buss | Anvil Bus |
| Roar | Ember SaturatorまたはLo-fi、Filter、Facet EQ、Crest Compressor、Utilityで組んだAudio Effect Rack |
| Auto Filter, Auto Filter Legacy | Filter。LFOまたはエンベロープフォロワー用にPeak Controllerが付く |
| Chorus-Ensemble, Chorus Legacy | Chorus |
| Auto Pan-Tremolo | Auto-pan (近似) |
| Auto Pan Legacy | Auto-pan (パンナーとして使われている場合) |
| Phaser-Flanger | Fruity Phaser, Fruity Flanger または Orbit (Doubler), モードに応じて |
| Spectrum | Wave Candy |
| Redux | Lo-fi |
| Erosion, Erosion Legacy | Corrode |
| Vinyl Distortion | Platter |
| Corpus | Soundboard |
| Spectral Time | Timeprism |
| Spectral Resonator | Harmonia |
| Looper | 空のEdison、またはミュートしたUtility |
| Arpeggiator | チャンネルのアルペジエーター |
| Chord、Pitch、Velocity、Note Length | クリップのノートに書き込まれる |
| MIDI Effect Rack | トラック上のデバイスとして、またはノートに書き込まれる |
| VST、VST3、AUプラグイン | 同じプラグイン。保存された状態も引き継がれる |

次のLiveのデバイスには、まだ対応するものがありません。これらは外され、インポートレポートに一覧で載ります。Analog、Electric、Tension、Collision、Impulse、Drum Sampler、External Instrument、Beat Repeat、Vocoder、Auto Shift、Shifter、Resonators、Redux Legacy、Filter Delay、Tuner、External Audio Effect、旧式のPhaser、Flanger、Frequency Shifter、Scale、Random、CC ControlのMIDIエフェクト、Max for Liveデバイスです。外されたインストゥルメントのトラックには内蔵のSynthが残るので、ノートは引き続き鳴ります。

## 知っておくと便利なこと

- Live標準のデバイスの多くは、設定とオートメーションごと、LYNX SHARE独自のものとして読み込まれます: EQ Eight、EQ Three、Channel EQ、Compressor、Glue Compressor、Multiband Dynamics、Limiter、Gate、Utility、Reverb、Hybrid Reverb、Delay、Echo、Grain Delay、Auto Filter、Saturator、Overdrive、Roar、Erosion、Vinyl Distortion、Corpus、Chorus-Ensemble、Redux、Auto Pan、Drum Buss、Spectral Time、Spectral Resonator、Looper、Simpler、Sampler、Drift、Operator、Wavetable、Meld、そして近似として Amp、Cabinet、Pedal、Dynamic Tube、Auto Pan-Tremolo、Phaser-Flanger。ほかは外され、インポートレポートに一覧で出ます。
- Instrument RackとAudio Effect Rackは、チェーン、ゾーン、マクロごと読み込まれ、Drum RackはLYNX SHAREのDrum Rackになります。LiveのArpeggiatorは、チャンネルのアルペジエーターになります。Pitch、Velocity、Chord、Note Length、MIDI Effect Rackは、ノートに書き込まれます。
- 省かれたものは、インポートレポートに一覧で載ります。
- デバイスビューでは、ラックがチェーンのデバイスをインラインで表示し、マクロマップモード (ラックの `マップ` ボタン) でデバイスのパラメーターをマクロに割り当てられます。Liveと同じです。
- セッションミキサーにはLiveのSolo / Cueスイッチがあり、ヘッドフォン用の `Cue Out` と `キューボリューム` を備えます。
- 書き出したセットでは、重なっているオーディオクリップをLiveがトリムします。
- Liveのセットのワープマーカーは、読み込み時に保持され、エクスポート時に書き戻されます。

## 関連ページ

- [プレイリスト](/wiki/playlist/)
- [レイアウト](/wiki/layouts/)
- [プロジェクトの読み込み](/wiki/importing-projects/)
- [ファイル形式](/wiki/file-formats/)
- [1つのプログラムに2つのワークフロー](/why/#workflows)
- [学ぶ: チュートリアル](/learn/)
