---
source: 393f37cab6
review: machine-translated, native review due in 0.1.36 (round 190zc-D); export with video, sections, converter: machine-translated in round 193c, native review due in 0.1.36
---
LYNX SHARE 会把文字和画面和歌曲保存在一起：你的笔记、歌曲的歌词，以及你配合着工作的视频。它们都保存在工程中。

## 笔记

从 `视图` 菜单打开笔记窗口。顶部的框选择笔记属于什么：`此工程`、选中的播放列表轨道、选中的混音器插入、播放头处或之前的最后一个标记，或选中的播放列表片段。文字跟随选择变化，所以每个轨道、插入、标记和片段都有自己的笔记。

- `停靠` 把窗口放到播放列表旁边，`浮动` 再把它在独立窗口中打开。
- 工程的笔记与歌词面板和工程备注是同一段文字。在 `.flp` 中它们就是 FL Studio 的备注。

## 歌词

`视图 › 歌词` 打开一个放歌曲歌词的面板，带段落和字数统计。在简易布局中，时间线标题栏上的 `歌词` 按钮可以打开它。录音时让它开着，歌词就一直在你眼前。

## 视频

1. 选择 `文件 › 导入 › 视频文件...`。视频会放到播放列表中的一条视频轨道上。
2. 右键单击视频轨道的标题，选择 `打开视频窗口`。画面会与歌曲同步播放。
3. 右键单击视频片段可以选择 `将声音提取为音频片段`，拖动它的边缘可以裁剪。拖动时按住 `Alt` 会脱离帧网格。

右键单击视频窗口可以选择 `保持宽高比`、`总在最前`、`全屏` 和 `叠加时间码`。再次打开工程时，窗口会以同样的大小回到同样的位置。

导入在 Windows 和 macOS 上使用系统的解码器，在 Linux 上需要 FFmpeg。要把视频和你的混音一起写出，请在导出窗口中勾选 `同时保存` 下的 `视频 (MP4)`。这在所有系统上都需要 FFmpeg。参见 [导出](/wiki/exporting/) 和 [故障排除](/wiki/troubleshooting/)。

## 相关

- [布局](/wiki/layouts/)
- [文件格式](/wiki/file-formats/)
- [从 BandLab、FL Studio Mobile 或 GarageBand 转过来](/wiki/coming-from-bandlab/)
