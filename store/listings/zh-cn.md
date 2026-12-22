# Store listing — 简体中文 (zh-cn)

<!-- Format: see en-us.md. Simplified Chinese; Partner Center may list it as zh-hans / zh-cn. -->

## Title

LYNX SHARE

## Short description

免费开源的DAW，一个程序提供三种工作流程：FL Studio风格的模式（Channel Rack、Piano Roll、Playlist、Mixer）、Ableton Live风格的片段启动，以及BandLab和FL Studio Mobile风格的简易单窗口模式。可打开.flp（含压缩包）、.als、.flm、.dawproject、GarageBand的.band和BandLab的.blx工程、Tracker模块和MIDI文件，并可导出.flp、.als、.dawproject、.flm和MIDI文件。

## Description

LYNX SHARE是一款免费开源的数字音频工作站，用来制作节拍和歌曲。它在一个程序里提供三种工作流程，可随时切换，不会改变工程：

• FL Studio风格的模式（默认）：带步进音序器的Channel Rack、模式、Piano Roll、带编曲的Playlist，以及带插入、发送和侧链的Mixer。
• Ableton Live风格的片段启动：片段和场景的网格、会话混音器，以及片段视图和设备视图。
• 简易工作流程，把BandLab易上手的单窗口风格和FL Studio Mobile的工作方式结合在一起：音轨和时间线、循环、打击垫和快速录音，还有引导式的第一首歌。

首次启动会询问你来自哪里，并打开相应的布局。

它的设计目标是保持轻快。

• 轻量：无锁音频引擎将通道和混音轨分配到所有 CPU 核心，自动跳过空闲通道，长音频直接从硬盘流式读取。
• 齐全：100 多款内置乐器和效果器——合成器（波表、FM，以及LYNX Model的敲击乐器物理模型）、鼓机、采样器、均衡器、压缩器、限幅器、混响、延迟、音高校正、可视化工具等等——外加可作用于任何旋钮的调制器（LFO、包络跟随器、步进音序器等）。
• 你的插件：支持 VST3、CLAP 和 VST2 乐器与效果器，每个插件都可选择在独立的沙箱进程中运行，插件崩溃也不会拖垮整个工程。
• 你的工程：打开FL Studio工程（.flp，也可是压缩包），包括模式、音符、混音器、自动化和采样；打开并保存Ableton Live 11/12套装（.als），包括Session片段；打开并保存DAWproject文件（.dawproject），可用于Bitwig、Studio One、Cubase等应用；可导出.flp回到FL Studio，也可为FL Studio Mobile保存.flm副本，并可导出MIDI文件；可导入FL Studio Mobile工程（.flm，部分支持）、GarageBand工程（.band，部分支持）、BandLab工程（.blx，部分支持）、LMMS工程（.mmp、.mmpz，部分支持）和MIDI文件。DirectWave、SoundFont、GigaStudio（.gig）、未加保护的Kontakt（.nki）、Decent Sampler（.dspreset）和Logic EXS24（.exs）乐器会作为DirectWave通道打开，视频文件可以放到播放列表上，并与混音一起导出。LYNX SHARE 不能打开Bitwig自己的.bwproject文件，请在Bitwig中导出DAWproject。
• Tracker 模块：.mod、.xm、.s3m 和 .it 文件连同采样、模式和速度一起打开，内置的跟踪器可以编辑音符。
• 更快地编排：用于整段歌曲部分的段落轨、自带音符的轨道片段、可隐藏或停用轨道以节省 CPU、能找到每个操作的命令搜索，以及并排打开两个工程并可在其间复制粘贴。
• 一起做音乐：把工程作为一个文件发出，或与最多三位朋友实时编辑，端到端加密。
• 音频编辑：Melodyne等ARA 2插件可直接在音频片段上工作，复音音符编辑器可移动和重新调音和弦中的单个音符，音频还可转换为MIDI。
• 低延迟：支持 ASIO（包括适用于任何设备的 LYNX SHARE 自带 ASIO 驱动）以及 WASAPI 共享和独占模式。
• 录制音频和 MIDI（也支持 MPE）、编辑音频、自动化任意参数，导出为 WAV、FLAC、MP3、OGG、AIFF、M4A 或分轨（stems）。
• 采样与预设：WAV（含提示点）、AIFF、FLAC、OGG、MP3、M4A 和 SFZ；插件预设支持 .fst、.fxp、.fxb、.vstpreset 和 .lynxpreset。
• 离线可用：无需账号，在你同意之前不会联网。
• 界面语言：简体中文、繁体中文、英语、葡萄牙语、西班牙语、法语、德语、日语、韩语等 15 种语言。

无需账号，没有订阅，没有广告，也没有遥测。匿名会话计数器只是一个需要你自己打开的开关，默认关闭。LYNX SHARE 是自由软件（GNU AGPL-3.0），源代码托管在 GitHub 上。

LYNX SHARE是独立项目，与Image-Line或Ableton无关联，也未获其认可。FL Studio和FL Studio Mobile是Image-Line Software的商标；Ableton和Live是Ableton AG的商标。其他产品名称是其各自所有者的商标。

LYNX SHARE 目前处于 Beta 阶段：仍可能有些不完善之处，如遇问题请在 GitHub 上反馈。

## What's new

LYNX SHARE 0.1.35 在每一项引擎测试中都比 0.1.34 更快（200 轨测试工程每个采样所需的指令减少 17 % 到 20 %），静音现在几乎不占资源。FL Studio 工程听起来更接近 FL：速度自动化与 FL 的渲染相差不超过一个采样，FL 的原生生成器按 FL 的调用方式渲染。新增：环绕声 Master（5.1、7.1、7.1.4），带 Surround Panner 和多声道导出；REAPER 风格的剃刀编辑；钢琴卷帘中 FL Studio 的 Infinite notes 和 Porta；每个效果器的 Delta listen；通道机架每行的步长；效果前的音量自动化；抑制齿音和电平匹配片段；新的调、速度和和弦检测器；以及面向手机和 OSC 应用的可选远程控制。“包络/乐器”和“杂项功能”页面以及插件窗口的三个选项卡都是 FL Studio 的。工具栏中的搜索框和布局切换、能查找插件的命令面板以及帮助 › 工作方式，让你更容易找到 LYNX 能做什么。导出到 FL Studio 会连同自动化写出 FL 自己的效果器。现在可以打开 Decent Sampler 和 EXS24 乐器、Opus 和 WebM 音频以及 Live 的二进制律动。插件窗口立即打开，绘制所需的工作更少，保存也不再让窗口卡住。根据你们的报告修复了很多问题，其中包括 Windows 上的 Synth1 和歌曲播放时的轨道静音与独奏，以及未安装 FL Studio 时的 Sytrus。

LYNX SHARE 0.1.33 是一次功能版本。FL Studio 原生插件无需安装 FL Studio 即可发声，原生效果器有了出厂预设，Playlist 新增固定轨道以及 Master 与返回轨行。另有：拉伸标记、M4A 与 AAC 采样、DirectWave 中的 SoundFont、.gig 和 Kontakt .nki 乐器、FL Studio 的 Save as 窗口和效果开关，以及停止时占用更少的 CPU。

## Features

1. 一个程序，三种工作流程：默认是FL Studio风格的模式，或Ableton Live风格的片段启动，或BandLab和FL Studio Mobile风格的简易工作流程
2. 打开FL Studio（.flp及压缩包）、Ableton Live（.als）、FL Studio Mobile（.flm）、DAWproject、GarageBand、BandLab和LMMS工程、Tracker模块以及MIDI文件；保存为.flp、.als、.dawproject、.flm副本和MIDI文件
3. 100 多款内置乐器和效果器
4. 支持 VST3、CLAP 和 VST2 插件，可选在独立进程中沙箱运行
5. 低延迟音频：ASIO、WASAPI 共享和独占模式
6. 多核引擎，在FL Studio的演示歌曲上比FL Studio占用更少的CPU和内存（在一台电脑上测得）
7. 音频和 MIDI 录音、音频编辑器、自动化片段
8. 导出 WAV、FLAC、MP3、OGG、AIFF、M4A 和分轨
9. 支持简体中文等 15 种界面语言
10. 免费开源（AGPL-3.0）：无需账号，无广告，无遥测
11. 支持托管ARA 2插件、复音音符编辑器和音频转MIDI
12. 打开 Tracker 模块（.mod、.xm、.s3m、.it），并在内置跟踪器中编辑音符
13. LYNX Model：马林巴、颤音琴、木琴、钟琴、管钟和卡林巴的物理模型
14. 可作用于任何旋钮的调制器：LFO、包络跟随器、ADSR、步进、随机、宏、按键跟踪和力度
15. 段落轨、隐藏和停用轨道，以及能找到每个命令的搜索
16. 在线会话：与最多三位朋友实时编辑工程，端到端加密
17. 离线可用：无需账号，在你允许之前不会联网

## Search terms

- DAW
- 编曲软件
- 音乐制作
- 做beat
- 音频编辑
- MIDI音序器
- VST宿主

## Screenshot captions

- 01-workspace.png — LYNX SHARE 工作区：浏览器、Playlist、Piano Roll、Channel Rack 和 Mixer
- 02-playlist.png — 在 Playlist 中编排 Pattern、音频和自动化
- 03-piano-roll.png — 在 Piano Roll 中编写旋律与和弦
- 04-mixer.png — 用插入、发送、侧链和内置效果器混音
- 05-instruments-effects.png — 步进音序器、内置合成器和参数均衡器
- 06-audio-editing.png — 在复音音符编辑器中逐个编辑和弦里的音符，或在Melodyne等ARA 2插件中打开音频片段
- 07-chord-helper.png — 和弦助手为选中的和弦推荐相关调性和借用和弦
- 08-drum-machine.png — 在简易工作流程的BandLab风格鼓机中编排节拍
- 09-helix-plus.png — 波表合成器Helix与Helix+：第三个振荡器、颗粒与频谱层、8个宏、可绘制的LFO和效果器
- 10-song-lanes-tracker.png — 用于歌曲段落与和弦的段落轨和和弦轨、内置的跟踪器（Tracker），以及可驱动任意旋钮的调制器
