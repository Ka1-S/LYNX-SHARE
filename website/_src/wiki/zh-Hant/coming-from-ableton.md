---
source: 619d0ae31a
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![片段啟動工作流程：播放清單旁邊有帶場景的片段格線](/assets/img/cliplaunch.webp)

LYNX SHARE 預設以 Pattern 版面啟動：通道機架、樣式和播放清單。片段啟動工作流程是選用的，會在播放清單旁加上帶場景的片段格線。LYNX SHARE 可讀寫 `.als` 套裝，但與 Ableton 沒有任何隸屬關係。

這一頁也適合 Bitwig Studio 使用者：片段格線的用法相同，Bitwig 的 DAWproject 檔案（`.dawproject`）可用 `檔案 › 開啟...` 開啟，並由 `檔案 › 匯出 › DAWproject (.dawproject)...` 寫出。

## 你的第一步

1. **選擇版面。** 第一次啟動 LYNX SHARE 時，歡迎卡片會問你從哪裡轉過來。點擊 `Ableton Live 或 Bitwig`：片段啟動工作流程會開啟。之後，`檢視 › 版面 › 片段啟動（Ableton Live）` 可隨時切換到它。
2. **填一個槽位。** 把一個取樣或樣式從瀏覽器拖到槽位裡，或在空槽上按右鍵並選擇 `在此放置樣式`。
3. **啟動。** 點擊片段左側的三角形，或點擊 `場景` 欄中某個場景的三角形來啟動整列。也可以開啟你的某個 `.als` 套裝（見下方）。

與 Live 的不同之處：

- 播放清單就是編排，它的軌道就是格線的各欄。啟動過片段的軌道會一直留在格線上，直到你按 `返回播放清單`。
- 格線之外的按鍵沿用 FL Studio。`Ctrl+Z` 復原一步，再按一次則是重做。
- 只有 Live 的部分內建裝置會被轉換（見須知）。第三方外掛會連同狀態一起帶過來。
- Pattern 版面，也就是 FL Studio 搭配通道機架和樣式的工作方式，可以處理同一個專案。

## 開啟 Live 套裝

1. 選擇 `檔案 › 開啟...`（`Ctrl+O`），選取 `.als` 檔案。Live 11 和 Live 12 儲存的套裝都能讀取。
2. 選擇 `檢視 › 版面 › 片段啟動（Ableton Live）`，即可使用片段格線，套裝中的 Session 片段和場景會放在這裡。
3. 用播放清單標題列中的 `Grid / Both / Song` 切換，可顯示格線、播放清單或兩者。
4. 選擇 `檔案 › 儲存`。它會詢問要把 `.lynx` 檔案寫到哪裡。`.als` 不會被更動。

`檢視 › 版面 › 樣式（FL Studio）` 可以切回去。`選項 › 一般設定...` 中也有同樣的選項。兩種版面下都能使用樣式和通道機架。

## 對應關係

| 在 Live 中 | 在 LYNX SHARE 中 |
|---|---|
| Session 檢視 | 片段啟動工作流程的片段格線 |
| Arrangement 檢視 | 播放清單 |
| 軌道 | 播放清單軌道，也就是片段格線的各欄 |
| 場景 | 場景，片段格線的各列。場景啟動時可以設定速度 |
| 啟動量化 | `全域`、`無`、8 小節到 1 小節，或 1/2 到 1/32 的音符長度，需要的話可以逐片段設定 |
| 啟動模式 | `觸發`、`門限`、`切換` 和 `重複` |
| 跟隨動作 | 動作 A 和動作 B，各有機率 |
| 片段停止按鈕 | 空槽可以有停止按鈕 |
| 返回 Arrangement | `返回播放清單` |
| 彎曲模式 | 片段啟動工作流程片段檢視中的 `拍`、`音調`、`紋理`、`Re-Pitch`、`複雜` 和 `Complex Pro`；請參閱[伸縮與彎曲模式](/wiki/stretch-and-warp-modes/) |
| Simpler、Sampler 和鼓機架 | LYNX SHARE 取樣器 |
| `.als` 套裝 | `.lynx` 專案檔案 |

## 片段格線

一個槽位可放一個樣式片段或音訊片段。

- 一條軌道一次只播放一個片段。啟動的片段會取代正在播放的那個。
- 啟動會等到啟動量化的下一個節點。
- `連奏` 會讓新片段從被取代片段播放到的位置開始。`循環` 是逐片段設定的。
- 場景可以插入、刪除和重新命名。
- 啟動過片段的軌道，在播放清單中會保持無聲，直到你按 `返回播放清單`。有一個選項可以在走帶停止時把軌道交還。

跟隨動作會在片段播放若干小節或若干遍之後執行。動作有 `無動作`、`停止`、`再次播放`、`上一個`、`下一個`、`第一個`、`最後`、`任意` 和 `其他`。有一個開關可為整個格線開啟或關閉跟隨動作。

與 Live 一樣，選取多個片段，在它們的選單中選擇 `建立跟隨動作鏈`（`Ctrl+Shift+Enter`）：每個片段播放一遍後接著播放下一個，最後一個跳回第一個。拖入片段啟動工作流程的格線或播放清單的音訊會被彎曲到專案的速度（LYNX extras 中的 `在 片段啟動工作流程中拖入的音訊跟隨速度`）。

## 從 .als 匯入的內容

- MIDI、音訊、群組和回傳軌道，速度、拍號、定位點、循環、混音設定（音量、聲像、靜音、獨奏、傳送）及其自動化。
- VST2 和 VST3 外掛及其狀態，前提是裝有同一個外掛。請參閱[第三方外掛](/wiki/plugins/)。
- Session 片段和場景，會匯入片段格線，連同其啟動模式、量化、連奏、循環、跟隨動作和停止按鈕。若想改放到播放清單上，每個場景一個區段，請修改 `選項 › 一般設定...` 中的 `Live 專案的工作階段片段`。
- MIDI 片段波封（Live 的片段自動化），作為該片段樣式的事件通道。未轉換的裝置的波封會列在報告中。
- 片段邊界之外的音符。只播放一次的片段會保留它們，所以移動片段邊界時，以及再次匯出該套裝時，它們都會回來。
- 彎曲標記。

## 匯出 .als

1. 選擇 `檔案 › 匯出 › Ableton Live 套裝 (.als)...`。
2. 在 `儲存為` 下選擇 `Live 12` 或 `Live 11（也可在 Live 12 中開啟）`。
3. 在 `取樣` 下，選擇把取樣複製到套裝的專案資料夾，或是直接引用它們所在的位置。
4. 選擇一個資料夾。套裝會存為 `<name> Project/<name>.als`。

| 會寫出 | 不會寫出 |
|---|---|
| 每個通道一條 MIDI 軌道，音符以 MIDI 片段呈現 | LYNX SHARE 自己的樂器和效果器，但 Helix 會變成 Wavetable。它們的軌道和音符會保留 |
| 帶有伸縮、移調、增益、淡化和彎曲模式的音訊軌道 | 效果器參數的自動化 |
| 群組、回傳和傳送 | 插入軌到插入軌的路由 |
| VST2 和 VST3 外掛及其狀態 | |
| 標記，以及音量、聲像和速度的自動化 | |
| 軌道音量、聲像和傳送的 MIDI 片段波封 | |
| 以 Session 片段和場景呈現的片段格線，以及機架和 Drum Rack | |

匯出之後的報告會列出被省略的內容。

## Live 的裝置會變成什麼

開啟 `.als` 套裝時，每個 Live 裝置都會在這張表中查找。表中有註明的地方，裝置的設定和自動化會一併帶過來；匯入報告會列出被省略的內容。

| Live 裝置 | 在 LYNX SHARE 中變成 |
|---|---|
| Simpler、Sampler | 一個 Sampler 通道，連同它的區域、波封、濾波器和循環 |
| Drum Rack、Instrument Rack、Audio Effect Rack | Drum Rack、Instrument Rack 和 Audio Effect Rack，連同鏈和巨集 |
| Operator | Tetra |
| Wavetable | Helix |
| Meld | Braid |
| Drift | 內建的 Synth |
| EQ Eight | Facet EQ |
| EQ Three | Prism Multiband（3 頻段） |
| Channel EQ | EQ |
| Utility | Utility |
| Delay、Echo | Echoform |
| Grain Delay | Pitch 模式的 Echoform |
| Reverb | Atrium |
| Hybrid Reverb | 由 Atrium（Shimmer 用 Halo）、Fruity Convolver、Facet EQ 和 Utility 組成的 Audio Effect Rack |
| Compressor | Crest Compressor（Expand 模式則是 Sentry Gate） |
| Glue Compressor | Bus 風格的 Crest Compressor |
| Multiband Dynamics | Prism Multiband |
| Limiter | Apex Limiter |
| Gate | Sentry Gate |
| Saturator | Ember Saturator |
| Overdrive | Distortion |
| Amp | Fret Channel (近似) |
| Cabinet | Facet EQ (近似) |
| Pedal, Dynamic Tube | Ember Saturator (近似) |
| Drum Buss | Anvil Bus |
| Roar | 由 Ember Saturator 或 Lo-fi、Filter、Facet EQ、Crest Compressor 和 Utility 組成的 Audio Effect Rack |
| Auto Filter, Auto Filter Legacy | Filter，其 LFO 或波封跟隨器用 Peak Controller |
| Chorus-Ensemble, Chorus Legacy | Chorus |
| Auto Pan-Tremolo | Auto-pan (近似) |
| Auto Pan Legacy | Auto-pan（當它作為聲像器使用時） |
| Phaser-Flanger | Fruity Phaser, Fruity Flanger 或 Orbit (Doubler), 取決於模式 |
| Spectrum | Wave Candy |
| Redux | Lo-fi |
| Erosion, Erosion Legacy | Corrode |
| Vinyl Distortion | Platter |
| Corpus | Soundboard |
| Spectral Time | Timeprism |
| Spectral Resonator | Harmonia |
| Looper | 一個空的 Edison，或一個靜音的 Utility |
| Arpeggiator | 通道的琶音器 |
| Chord、Pitch、Velocity、Note Length | 寫入片段的音符中 |
| MIDI Effect Rack | 其裝置照原樣放在軌道上，或寫入音符中 |
| VST、VST3 和 AU 外掛 | 同一個外掛，連同它儲存的狀態 |

下列 Live 裝置目前沒有對應的項目。它們會被捨棄，並列在匯入報告中：Analog、Electric、Tension、Collision、Impulse、Drum Sampler、External Instrument、Beat Repeat、Vocoder、Auto Shift、Shifter、Resonators、Redux Legacy、Filter Delay、Tuner、External Audio Effect、舊版的 Phaser、Flanger 和 Frequency Shifter、Scale、Random 和 CC Control MIDI 效果器，以及 Max for Live 裝置。被捨棄的樂器會讓它的軌道留下內建的 Synth，所以音符仍然會發聲。

## 須知

- Live 自己的許多裝置會變成 LYNX SHARE 自己的，並保留其設定和自動化：EQ Eight、EQ Three、Channel EQ、Compressor、Glue Compressor、Multiband Dynamics、Limiter、Gate、Utility、Reverb、Hybrid Reverb、Delay、Echo、Grain Delay、Auto Filter、Saturator、Overdrive、Roar、Erosion、Vinyl Distortion、Corpus、Chorus-Ensemble、Redux、Auto Pan、Drum Buss、Spectral Time、Spectral Resonator、Looper、Simpler、Sampler、Drift、Operator、Wavetable 和 Meld，以及近似轉換的 Amp、Cabinet、Pedal、Dynamic Tube、Auto Pan-Tremolo 和 Phaser-Flanger。其他的會被捨棄並列在匯入報告中。
- 樂器機架和音訊效果器機架會連同其鏈、區域和巨集一起匯入，Drum Rack 會變成 LYNX SHARE 的 Drum Rack。Live 的 Arpeggiator 會變成通道的琶音器。Pitch、Velocity、Chord、Note Length 和 MIDI Effect Rack 會寫入音符。
- 匯入報告會列出被省略的內容。
- 在 Device View 中，機架會內嵌顯示其鏈中的裝置，Macro Map 模式（機架的 `映射` 按鈕）會把裝置參數交給巨集，與 Live 一樣。
- Session 混音器有 Live 的 Solo / Cue 開關，附有給耳機用的 `Cue Out` 和 `監聽音量`。
- 在匯出的套裝中，Live 會修剪彼此重疊的音訊片段。
- Live 套裝中的彎曲標記在匯入時會保留，匯出時會寫回去。

## 相關頁面

- [播放清單](/wiki/playlist/)
- [版面](/wiki/layouts/)
- [匯入專案](/wiki/importing-projects/)
- [檔案格式](/wiki/file-formats/)
- [同一個程式裡的兩種工作流程](/why/#workflows)
- [學習：教學](/learn/)
