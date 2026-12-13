---
source: a605d98bf0
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
全新的 LYNX SHARE 已经可以播放了。它带有三首演示歌曲，以及一套由它自己的乐器生成的声音。安装包里没有采样的鼓组或循环，一切都是生成的，这让下载体积保持很小。你可以从[浏览器](/wiki/browser/)带入自己的采样。

## 演示歌曲

这三首都由 LYNX SHARE 项目用它自己的乐器和 Loop Starter 自己的鼓组制作。它们可以自由使用、修改和分享，工程信息里也这样写明。它们都不含采样文件，所以不会出现缺失文件。

| 歌曲 | 风格 | 展示的内容 |
|---|---|---|
| `Night Drive`（即 `LYNX 演示歌曲`） | 电子，124 BPM | 完整的编曲：鼓通道（Kick、Clap、Hat、Snare）、一个 Reese Bass、一个 Pad、一个 Pluck 和一个 Supersaw 主音，分别位于不同的混音台插入轨上，带有效果器和 Master 外观 |
| `Late Bus` | 嘻哈，C 小调，90 BPM，16 小节 | 来自 Loop Starter 的 boom-bap 律动、一个次低音贝斯、柔和 pad 上的七和弦，以及从第 9 小节进入的钟声旋律线。标记：`Intro`、`Verse`、`Hook` |
| `Sunrise` | 流行，G 大调，112 BPM，16 小节 | 四四拍底鼓律动、八分音符贝斯、Supersaw 上的宽广和弦，以及从第 9 小节开始的拨弦旋律。标记：`Intro`、`Verse`、`合唱` |

`Late Bus` 和 `Sunrise` 是用简易布局的音轨和单旋钮效果器写成的，所以它们展示了一首歌在那里的样子：乐器音轨、每条音轨上的一个目标旋钮（比如 `房间` 或 `回声`），以及 Master 外观。`Night Drive` 是项目截图中使用的那首歌。

## 在哪里打开它们

- 在欢迎屏幕和简易布局中，`从演示歌曲或模板开始...` 会列出它们，并带有风格和预听。
- `帮助 › 欢迎屏幕...` 会再次打开欢迎屏幕。
- 安装程序、zip、`.dmg` 和 `.tar.gz` 里也包含 `Demo.lynx`，也就是 `Night Drive`。用 `文件 › 打开...` 打开它。
- 在终端中，`LYNX --showcase <out.lynx>` 会写出 `Night Drive`。见[命令行](/wiki/command-line/)。

打开一首演示歌曲，按 `Space` 播放，然后随便改动什么。从 Start from 列表中打开的演示是一个新的、未保存的工程，所以绝不会被意外覆盖。

## 其他内容

- **LYNX SHARE 自己乐器的声音**：内置合成器的预设，以及其他乐器的预设库，可在各乐器的预设菜单中找到。
- **浏览器中的 LYNX 内容**：在简易布局中，`LYNX 内容` 部分列出 LYNX SHARE 自己的声音、节拍和效果链，并带有乐器、风格和情绪的标签。`标签` 按钮和搜索框中的 `#tag` 可以筛选它们。
- **Loop Starter**：用 LYNX SHARE 自己的鼓组做成的各种风格的节拍。
- **出厂效果链**：现成的效果器链，分为人声、吉他、贝斯、鼓、键盘、Lo-fi 和空间。
- **LYNX Model**：LYNX SHARE 自己的物理建模乐器，有六种琴槌音色：马林巴、颤音琴、木琴、钟琴、管钟和卡林巴。
- **JSFX 脚本**：31 个免费脚本，见[插件](/wiki/plugins/)。
- **没有 FL Studio 也能用 FL Keys**：`FL Keys` 用随 LYNX SHARE 附带的数据播放 `Rhodes`、`Grand Piano` 和 `Roto Organ`。其中的钢琴是来自 CC0 VCSL 库的立式钢琴，而不是 FL Studio 的三角钢琴。

## 相关

- [从这里开始](/wiki/getting-started/)
- [简易布局](/wiki/simple-layout/)
- [内置乐器和效果器](/wiki/built-in/)
- [浏览器](/wiki/browser/)
