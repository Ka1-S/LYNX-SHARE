---
source: 619d0ae31a
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![片段启动布局：播放列表旁边是带有场景的片段网格](/assets/img/cliplaunch.webp)

LYNX SHARE 默认以模式工作流程启动：通道机架、样式和播放列表。片段启动工作流程是可选的，它会在播放列表旁边增加一个带有场景的片段网格。LYNX SHARE 可以读取和写入 `.als` 套装。它与 Ableton 没有任何关联。

这一页也适合 Bitwig Studio 用户：片段网格的用法相同，Bitwig 的 DAWproject 文件（`.dawproject`）可用 `文件 › 打开...` 打开，并由 `文件 › 导出 › DAWproject (.dawproject)...` 写出。

## 你的第一步

1. **选择布局。** 第一次启动 LYNX SHARE 时，欢迎卡片会问你从哪里转过来。点击 `Ableton Live 或 Bitwig`：片段启动布局会打开。之后，`视图 › 布局 › 片段启动（Ableton Live）` 可随时切换到它。
2. **填一个槽位。** 把一个采样或样式从浏览器拖到槽位里，或右键单击空槽并选择 `在此放置样式`。
3. **启动。** 点击片段左侧的三角形，或点击 `场景` 列中某个场景的三角形来启动整行。也可以打开你的某个 `.als` 套装（见下文）。

与 Live 的不同之处：

- 播放列表就是编排，它的轨道就是网格的各列。启动过片段的轨道会一直留在网格上，直到你按 `返回播放列表`。
- 网格之外的按键沿用 FL Studio。`Ctrl+Z` 撤销一步，再按一次则重做。
- 只有 Live 的部分自带设备会被转换（见须知）。第三方插件会连同状态一起带过来。
- 模式布局，也就是 FL Studio 带通道机架和样式的工作方式，可以处理同一个工程。

## 打开 Live 套装

1. 选择 `文件 › 打开...`（`Ctrl+O`），然后选取 `.als` 文件。Live 11 和 Live 12 保存的套装都可以读取。
2. 选择 `视图 › 布局 › 片段启动（Ableton Live）`，即可使用片段网格；套装中的会话片段和场景会放在这里。
3. 用播放列表标题栏中的 `Grid / Both / Song` 开关来显示网格、播放列表，或两者同时显示。
4. 选择 `文件 › 保存`。它会询问把 `.lynx` 文件写到哪里。`.als` 文件不会被更改。

`视图 › 布局 › 样式（FL Studio）` 可以切换回去。`选项 › 常规设置...` 中也有同样的选项。两种布局下，样式和通道机架都仍然可用。

## 对应关系

| 在 Live 中 | 在 LYNX SHARE 中 |
|---|---|
| 会话视图 | 片段启动工作流程的片段网格 |
| 编排视图 | 播放列表 |
| 轨道 | 播放列表轨道，也就是片段网格的各列 |
| 场景 | 场景，即片段网格的各行。场景在启动时可以设定速度 |
| 启动量化 | `全局`、`无`、从 8 小节到 1 小节，或从 1/2 到 1/32 的音符时值，需要的话可以按片段设置 |
| 启动模式 | `触发`、`门限`、`切换` 和 `重复` |
| 跟随动作 | 动作 A 和动作 B，各有各的概率 |
| 片段停止按钮 | 空槽位可以有停止按钮 |
| 返回编排视图 | `返回播放列表` |
| 扭曲模式 | 片段启动工作流程的片段视图中的 `拍`、`音调`、`纹理`、`Re-Pitch`、`复杂` 和 `Complex Pro`；见[拉伸和扭曲模式](/wiki/stretch-and-warp-modes/) |
| Simpler、Sampler 和鼓机架 | LYNX SHARE 采样器 |
| `.als` 套装 | `.lynx` 工程文件 |

## 片段网格

一个槽位里可以放一个样式片段或一个音频片段。

- 一条轨道一次只播放一个片段。新启动的片段会取代正在播放的那个。
- 启动会等到启动量化的下一个步点。
- `连奏` 让新片段从被取代片段已播放到的位置开始。`循环` 是按片段设置的。
- 场景可以插入、删除和重命名。
- 启动过片段的轨道在播放列表中保持静默，直到你按下 `返回播放列表`。有一个选项可以在走带停止时把轨道交还回去。

跟随动作在片段播放若干小节或若干遍之后执行。动作有 `无动作`、`停止`、`再次播放`、`上一个`、`下一个`、`第一个`、`最后`、`任意` 和 `其他`。一个开关可为整个网格打开或关闭跟随动作。

与 Live 一样，选中多个片段，在它们的菜单中选择 `创建跟随动作链`（`Ctrl+Shift+Enter`）：每个片段播放一遍后接着播放下一个，最后一个跳回第一个。拖入片段启动工作流程的网格或播放列表的音频会被扭曲到工程速度（LYNX 附加功能中的 `在 Clip-launch 布局中拖入的音频跟随速度`）。

## 从 .als 导入的内容

- MIDI 轨道、音频轨道、编组轨道和返回轨道，速度、拍号、定位点、循环、混音器设置（音量、声像、静音、独奏、发送）及其自动化。
- VST2 和 VST3 插件及其状态，前提是安装了相同的插件。见[第三方插件](/wiki/plugins/)。
- 会话片段和场景，导入到片段网格中，带着它们的启动模式、量化、连奏、循环、跟随动作和停止按钮。如果想改为把它们放到播放列表上（每个场景一个区段），请更改 `选项 › 常规设置...` 中的 `Live 工程的会话片段`。
- MIDI 片段包络（Live 的片段自动化），作为该片段样式的事件通道。未转换的设备的包络会列在报告中。
- 片段边界之外的音符。只播放一次的片段会保留它们，所以移动片段边界时，以及再次导出该套装时，它们都会回来。
- 扭曲标记。

## 导出 .als

1. 选择 `文件 › 导出 › Ableton Live 套装 (.als)...`。
2. 在 `保存为` 下选择 `Live 12` 或 `Live 11（也可在 Live 12 中打开）`。
3. 在 `采样` 下，选择把采样复制到套装的工程文件夹中，或者引用它们当前所在的位置。
4. 选择一个文件夹。套装会保存为 `<name> Project/<name>.als`。

| 会写入 | 不会写入 |
|---|---|
| 每个通道一条 MIDI 轨道，其音符作为 MIDI 片段 | LYNX SHARE 自己的乐器和效果器，但 Helix 会变成 Wavetable。它们的轨道和音符会保留 |
| 带有拉伸、移调、增益、淡化和扭曲模式的音频轨道 | 效果器参数的自动化 |
| 编组、返回轨道和发送 | 插入轨到插入轨的路由 |
| 带状态的 VST2 和 VST3 插件 | |
| 标记，以及音量、声像和速度自动化 | |
| 轨道音量、声像和发送的 MIDI 片段包络 | |
| 片段网格，作为会话片段和场景，机架和 Drum Rack | |

导出之后会有一份报告，列出被略去的内容。

## Live 的设备及其对应结果

打开 `.als` 套装时，每个 Live 设备都会在这张表中查找。表中写明的地方，设备的设置和自动化会一起带过来；导入报告会列出被略去的内容。

| Live 设备 | 在 LYNX SHARE 中变成 |
|---|---|
| Simpler、Sampler | 一个 Sampler 通道，带有它的区域、包络、滤波器和循环 |
| Drum Rack、Instrument Rack、Audio Effect Rack | Drum Rack、Instrument Rack 和 Audio Effect Rack，带有链和宏 |
| Operator | Tetra |
| Wavetable | Helix |
| Meld | Braid |
| Drift | 内置 Synth |
| EQ Eight | Facet EQ |
| EQ Three | Prism Multiband（3 频段） |
| Channel EQ | EQ |
| Utility | Utility |
| Delay、Echo | Echoform |
| Grain Delay | 音高模式下的 Echoform |
| Reverb | Atrium |
| Hybrid Reverb | 由 Atrium（Shimmer 用 Halo）、Fruity Convolver、Facet EQ 和 Utility 构成的 Audio Effect Rack |
| Compressor | Crest Compressor（扩展模式下为 Sentry Gate） |
| Glue Compressor | Crest Compressor，Bus 风格 |
| Multiband Dynamics | Prism Multiband |
| Limiter | Apex Limiter |
| Gate | Sentry Gate |
| Saturator | Ember Saturator |
| Overdrive | Distortion |
| Amp | Fret Channel (近似) |
| Cabinet | Facet EQ (近似) |
| Pedal, Dynamic Tube | Ember Saturator (近似) |
| Drum Buss | Anvil Bus |
| Roar | 由 Ember Saturator 或 Lo-fi、Filter、Facet EQ、Crest Compressor 和 Utility 构成的 Audio Effect Rack |
| Auto Filter, Auto Filter Legacy | Filter，其 LFO 或包络跟随器用 Peak Controller |
| Chorus-Ensemble, Chorus Legacy | Chorus |
| Auto Pan-Tremolo | Auto-pan (近似) |
| Auto Pan Legacy | Auto-pan（用作声像器时） |
| Phaser-Flanger | Fruity Phaser, Fruity Flanger 或 Orbit (Doubler), 取决于模式 |
| Spectrum | Wave Candy |
| Redux | Lo-fi |
| Erosion, Erosion Legacy | Corrode |
| Vinyl Distortion | Platter |
| Corpus | Soundboard |
| Spectral Time | Timeprism |
| Spectral Resonator | Harmonia |
| Looper | 一个空的 Edison，或一个静音的 Utility |
| Arpeggiator | 通道的琶音器 |
| Chord、Pitch、Velocity、Note Length | 写入片段的音符中 |
| MIDI Effect Rack | 按轨道上的原样保留其设备，或写入音符中 |
| VST、VST3 和 AU 插件 | 同一个插件，带着它保存的状态 |

下列 Live 设备目前没有对应项。它们会被丢弃，导入报告会列出它们：Analog、Electric、Tension、Collision、Impulse、Drum Sampler、External Instrument、Beat Repeat、Vocoder、Auto Shift、Shifter、Resonators、Redux Legacy、Filter Delay、Tuner、External Audio Effect、旧版的 Phaser、Flanger 和 Frequency Shifter，Scale、Random 和 CC Control MIDI 效果器，以及 Max for Live 设备。被丢弃的乐器会让它的轨道留下内置 Synth，所以音符仍然能播放。

## 须知

- Live 自己的许多设备会作为 LYNX SHARE 自己的设备导入，连同设置和自动化：EQ Eight、EQ Three、Channel EQ、Compressor、Glue Compressor、Multiband Dynamics、Limiter、Gate、Utility、Reverb、Hybrid Reverb、Delay、Echo、Grain Delay、Auto Filter、Saturator、Overdrive、Roar、Erosion、Vinyl Distortion、Corpus、Chorus-Ensemble、Redux、Auto Pan、Drum Buss、Spectral Time、Spectral Resonator、Looper、Simpler、Sampler、Drift、Operator、Wavetable 和 Meld，以及近似转换的 Amp、Cabinet、Pedal、Dynamic Tube、Auto Pan-Tremolo 和 Phaser-Flanger。其余的会被丢弃并列在导入报告中。
- Instrument Rack 和 Audio Effect Rack 会连同链、区域和宏一起导入，Drum Rack 会变成 LYNX SHARE 的 Drum Rack。Live 的 Arpeggiator 会变成通道的琶音器。Pitch、Velocity、Chord、Note Length 和 MIDI Effect Rack 会写入音符。
- 导入报告会列出被略去的内容。
- 在设备视图中，机架会内联显示其链中的设备，宏映射模式（机架的 `映射` 按钮）会把设备参数交给宏，与 Live 一样。
- 会话混音器有 Live 的独奏 / Cue 开关，带给耳机用的 `Cue Out` 和 `监听音量`。
- 在导出的套装中，Live 会修剪相互重叠的音频片段。
- Live 套装中的扭曲标记在导入时保留，导出时写回。

## 相关

- [播放列表](/wiki/playlist/)
- [布局](/wiki/layouts/)
- [导入工程](/wiki/importing-projects/)
- [文件格式](/wiki/file-formats/)
- [一个程序，两种工作流程](/why/#workflows)
- [学习：教程](/learn/)
