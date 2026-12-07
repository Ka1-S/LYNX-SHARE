---
source: f8439fbe82
---
`文件 › 打开...`（`Ctrl+O`）可以打开 LYNX SHARE 自己的 `.lynx` 工程，也可以打开 `.flp`、`.als`、`.flm`、`.dawproject`、`.band`、`.blx`、`.mmp`、`.mmpz`、`.mid`、`.zip` 和 tracker 模块（`.mod`、`.xm`、`.s3m`、`.it`）文件。来自其他程序的工程属于导入：它会成为一个新的、未保存的 LYNX SHARE 工程，原文件绝不会被写入。

## 打开来自其他程序的工程

1. 选择 `文件 › 打开...`，然后选取 `.flp`、`.als`、`.flm`、`.dawproject`、`.band`、`.blx`、`.mmp`、`.mmpz`、`.mid`、`.zip` 或跟踪器模块（`.mod`、`.xm`、`.s3m`、`.it`）文件。
2. 等待 LYNX SHARE 查找工程的插件和采样。
3. 如果有内容没有找到，会打开 `缺失的文件` 窗口。请把它指向你的采样，或者关闭它。
4. 标题栏现在会显示工程的来源，例如“（从 FL Studio 导入）”。
5. 选择 `文件 › 保存`。LYNX SHARE 会询问把 `.lynx` 文件写到哪里。

## 能带过来什么

| 格式 | 会转换 | 不会转换 |
|---|---|---|
| `.flp`（FL Studio） | 通道、采样、样式、滑音和滑奏音符、所有编排、标记、拍号变化、自动化、控制器关联、带路由的混音台、侧链、轨道 EQ 和原生效果器 | FLEX 包是加密的，永远不会被打开。FLEX 通道会得到一个按其预设名称选定的合成器音色 |
| `.als`（Live 11 和 12） | MIDI 轨道、音频轨道、编组轨道和返回轨道，速度、拍号、定位点、循环，音量、声像、静音、独奏和发送及其自动化，会话片段和场景，扭曲标记，机架和 Drum Rack，以及 Live 自己的许多设备（EQ Eight、Compressor、Glue Compressor、Reverb、Hybrid Reverb、Delay、Grain Delay、Auto Filter、Saturator、Roar、Utility、Simpler、Drift、Operator、Wavetable 等），作为 LYNX SHARE 自己的设备 | Live 中没有 LYNX SHARE 对应项的设备（Amp、Cabinet、Beat Repeat、Vocoder 等）会被丢弃并列出 |
| `.flm`（FL Studio Mobile） | 速度、拍号、每个通道一个混音插入轨、每条泳道一条播放列表轨道、样式、带偏移和音高的音频片段、鼓组、DW Sampler 和 `.dwp` 程序、Slicer、MiniSynth、Transistor Bass、3x Osc、GMSynth 和 SuperSaw、效果器、自动化和和弦集 | FLM 的其他发生器改用内置合成器播放 |
| `.dawproject`（Bitwig Studio、Studio One、Cubase 等程序） | 轨道、文件夹、片段、音符、带扭曲标记的音频、自动化、速度、标记、带发送的混音台、进入片段网格的场景，以及带状态的 VST3、VST2 和 CLAP 插件。该格式的 EQ、压缩器、门限和限制器会变成 LYNX SHARE 自己的设备 | 音符效果器、逐音符表情和其他程序自己的设备会列在导入报告中 |
| `.band`（GarageBand 10、GarageBand for iOS） | 轨道、MIDI 和音频区域、速度、拍号、调性、作为标记的段落、电平、声像和静音，作为简易工作流程的音轨。GarageBand for iOS 中制作的 Sampler 乐器 | 乐器音轨用内置合成器和鼓来播放。Drummer 区域、take 文件夹和速度变化会被列出。GarageBand 11 及更早版本的工程无法读取 |
| `.blx`（BandLab） | 轨道、带循环的 MIDI 和音频区域、速度、拍号、调性、音量、声像和静音、音量和声像自动化以及常用效果器，作为简易工作流程的音轨 | 乐器音轨用内置合成器和鼓来播放。其他效果器和 Mastering 预设会被舍去并列出。只在自制的测试工程上测试过 |
| `.mid` | 音符、拍号和所有速度变化 | MIDI 文件不含声音：通道会得到 LYNX SHARE 合成器或一个 MIDI Out 通道 |
| `.mmp`, `.mmpz`（LMMS 1.2 和 1.3） | Song Editor 的音轨和样式、作为样式的 Beat/Bassline 编辑器、采样音轨、音量、声像、音高、混音台电平和速度的自动化、带发送的 FX 混音台；TripleOscillator 用 3x Osc，AudioFileProcessor 用 Sampler，Kicker 用 LYNX Kick，Sf2 Player 用 LYNX Soundfont，VeSTige 作为 VST 插件 | 其他乐器会变成空的 Sampler 通道；LADSPA 效果器、大多数 LMMS 效果器、DrumSynth 采样、控制器和音符的弯音会列在导入报告中 |
| `.mod`、`.xm`、`.s3m`、`.it`（跟踪器模块） | 乐器变成带采样的 Sampler 通道、样式、作为播放列表的顺序列表、行速度和节拍速度、音符音量、声像、延迟和切断；音量和声像变化作为通道的事件（MOD 和 XM），滑音、颤音、琶音和音高包络作为音符的音高曲线 | 其他效果和乐器包络会计入导入报告。`视图 › 跟踪器` 以跟踪器的方式编辑音符 |
| `.zip` | FL Studio 的压缩循环包，或连同采样导出的工程：解压到它自己的文件夹，然后打开其中的工程及其采样 | |

`.flp` 或 `.dawproject` 中的第三方 VST2、VST3 和 CLAP 插件，以及 `.als` 中的 VST2 和 VST3 插件，如果你的电脑上安装了相同的插件，就会带着保存的状态加载。

## FL Studio 自己的插件

FL Studio 的发生器和效果器不会被加载。LYNX SHARE 读取它们保存的设置，并在自己重建的引擎上播放。每个引擎都有一个质量等级，从 `Exact`（在所有测试过的状态下都与原版逐位一致）到 `Placeholder`（设置会保留，但插件静音或让音频直通）。各等级的含义见[从 FL Studio 转来](/wiki/coming-from-fl-studio/)。

没有安装 FL Studio 也能打开 `.flp`。有些引擎需要波形、采样或脉冲响应，它们会在运行时从你自己的 FL Studio 安装中读取。

使用 FL Studio 的“FL Studio Mobile Rack”的 `.flp`（FL Studio Mobile 自己的“Save as FLP”会为每个乐器轨道写出一个）会在与 `.flm` 相同的引擎上播放它的乐器和效果器，“FL Studio Mobile Rack FX”效果器也一样。带鼓组或多个乐器的机架仍使用内置合成器播放。

## FL Studio Mobile 出厂音色

`.flm` 使用的出厂音色（鼓组、DirectWave 程序、SoundFont、GMSynth 波形）属于 FL Studio Mobile，从不随 LYNX SHARE 一起发布。LYNX SHARE 会在你自己的 App 副本的 `Resources` 文件夹中查找它们：在 `设置 › 文件 › FL Studio Mobile 资源` 下添加它（选择它上一级的文件夹，或选择 FL Studio 安装文件夹，也可以）。FL Studio 的安装只包含其中一部分，并且在你的文件夹之后才搜索。仍然缺失的文件会列在缺失的文件窗口中。

## 缺失的采样

![缺失的文件窗口的采样标签页：找到的文件为绿色，缺失的为琥珀色，带有 Search folder、Locate 和 Skip](/assets/img/wiki/missing-files.webp)

`采样` 标签页列出每个未找到的采样，以及它保存的路径和使用它的对象。

| 命令 | 作用 |
|---|---|
| `搜索文件夹...` | 在文件夹及其子文件夹中搜索所有缺失的采样 |
| `定位...` | 询问某一个采样在哪里。在同一文件夹中找到的其他采样也会一并采用 |
| `跳过` | 略过该采样。它的通道保持静默 |

`应用` 会使用已找到的文件。

`自动找到` 标签页列出 LYNX SHARE 自己在其他文件夹中找到的文件。请保存工程，以保留这些新位置。

## 缺失的插件

LYNX SHARE 按标识符查找每个第三方插件，然后按文件，再按名称。以 VST2 保存的工程可以用同一产品的 VST3 打开，反过来也一样，但此时使用默认设置。

当某个效果器没有安装时，一个作用相同的 LYNX SHARE 效果器会占据这个插槽：混响换混响，压缩器换压缩器。

- 插槽显示原插件的名称，并带有 LYNX SHARE 徽标。
- 如果能读取保存的状态，就会转换设置。否则替代插件从默认预设开始。产品、它们的替代插件，以及每个产品转换哪些内容的对照表，见 [PLUGIN_FALLBACK.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/docs/PLUGIN_FALLBACK.md)。
- 原插件参数的自动化会保留，但不会驱动替代插件。
- 原插件的引用和状态仍保留在工程中。装上该插件后，工程会再次用它打开。
- 替代插件插槽右键菜单中的 `旁通此工程的所有LYNX SHARE替代` 可一次性关闭所有替代插件。

开关是 `选项 › 常规设置...` 中的 `用LYNX SHARE对应插件替代缺失的插件`，默认开启。关闭后，缺失效果器的插槽会从混音台中略去。缺失的乐器不做替代。它会变成一个内置合成器，预设按通道名称选定。

要找回真正的插件，请先安装它，选择 `选项 › 扫描插件`，然后重新打开工程。

## MIDI 文件

![导入 MIDI 数据窗口：轨道、通道、通道类型和选项](/assets/img/wiki/midi-import-dialog.webp)

`文件 › 打开...` 会从 MIDI 文件创建新工程。`文件 › 导入 › MIDI文件...` 则先打开 `导入MIDI数据` 窗口，让你选择导入什么。

| 设置 | 作用 |
|---|---|
| `要导入哪些轨道？` | 所有轨道，或其中一条 |
| `要导入哪些通道？` | 单击某个 MIDI 通道可将其略去。右键单击则只保留该通道 |
| `通道类型` | `LYNX SHARE合成器` 或 `MIDI Out` |
| `开始新工程` | 开始一个空白工程。关闭：添加到已打开的工程中 |
| `每个轨道创建一个通道` | 关闭：每个 MIDI 通道一个通道 |
| `为新通道设置混音轨道` | 把新通道路由到连续的混音插入轨 |
| `导入拍号` | 文件的拍号成为工程的拍号 |

在[钢琴卷帘](/wiki/piano-roll/)中按 `Ctrl+M` 可把 MIDI 文件导入当前通道。

## 从另一个工程导入轨道

`文件 › 导入 › 来自另一个项目的轨道...` 会把另一个工程的轨道带入当前打开的工程，无需关闭它。它能读取 `文件 › 打开...` 能读取的所有格式。

1. 选择工程。一个窗口会列出它的播放列表轨道以及每条轨道里有什么。
2. 勾选你想要的轨道。
3. 选择是否带上 `包含混音器插槽和效果` 和 `包含自动化`，以及 `放置于` 歌曲开头还是时间选区的开头。
4. 单击导入。新的轨道、通道、样式和插入轨作为一步到达，所以一次撤销就能全部撤回。

## 须知

- `帮助 › 缺失的文件...` 可以在之后再次打开该窗口。`帮助 › 上次工程导入报告` 列出哪些内容被近似还原、被略去或未安装。
- Live 套装的会话片段会进入片段启动布局的片段网格。`选项 › 常规设置...` 中的 `Live 工程的会话片段` 则会改为把它们放在播放列表上。

## 相关

- [文件格式](/wiki/file-formats/)
- [从 FL Studio 转来](/wiki/coming-from-fl-studio/)
- [从 Ableton Live 转来](/wiki/coming-from-ableton/)
- [插件](/wiki/plugins/)
- [导出](/wiki/exporting/)
