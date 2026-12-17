---
source: bdb709abb4
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
下面每个标题是一个问题。如果没有你的问题，请按末尾所述的方式报告。

## 启动程序

### Windows：首次启动时 SmartScreen 发出警告

这个可执行文件尚未进行代码签名，所以你第一次运行时 SmartScreen 可能会发出警告。

1. 单击 `More info`。
2. 单击 `Run anyway`。

安装程序不需要管理员权限。

### macOS：“无法打开”

这个应用没有经过 Apple 公证，也没有 Developer ID 签名，所以首次启动需要多一步操作。

1. 把 LYNX SHARE 拖到 `Applications`。
2. 右键单击（按住 Control 单击）它，选择 `打开`。
3. 再次单击 `打开`。

在 macOS 15 Sequoia 或更新版本上，先尝试打开一次，然后进入 `System Settings › Privacy & Security`，单击 `Open Anyway`。或者在终端中运行：

```
xattr -dr com.apple.quarantine /Applications/LYNX.app
```

你第一次录音时，macOS 会请求麦克风权限。

### Linux：AppImage 无法启动

LYNX SHARE 需要 x86_64 系统，glibc 2.35 或更新（Ubuntu 22.04、Debian 12、Fedora 36、当前的 Arch 或 Manjaro），以及 X11 或 XWayland。

1. 用下面的两条命令，让文件可执行并运行它。
2. 如果仍然无法启动，请安装 libfuse2。该软件包在 Ubuntu 22.04 上是 `libfuse2`，在 Ubuntu 24.04 上是 `libfuse2t64`，在 Arch 上是 `fuse2`，在 Fedora 上是 `fuse-libs`。
3. 如果你不想安装它，可以改为下载 `.tar.gz`，解压后运行 `./install.sh`。

```
chmod +x LYNX-*.AppImage
./LYNX-*.AppImage
```

`./install.sh` 会为你的用户把 LYNX SHARE 安装到 `~/.local` 下，并带有菜单项。`./install.sh --uninstall` 则将其移除。

### LYNX SHARE 没能完成启动

如果某次启动在窗口准备好之前就结束了（崩溃、卡住，或被系统终止），下一次启动就是**安全启动**。这是 LYNX SHARE 自己完成的，你什么都不用做，安全启动之后的那一次是正常启动。

安全启动会跳过启动时从上次会话和你的插件中读取的内容：

- 启动工程：改为打开一个空的默认工程。你在命令行中给出的文件会在不带第三方插件的情况下打开；
- 起始页；
- 主窗口保存的位置和大小，以及面板布局。这两个文件会保留下来，在[设置文件夹](/wiki/install/)中被重命名为 `main-window (before safe start).txt` 和 `workspace (before safe start).txt`，并且不会被读取；
- 启动时的插件扫描，以及在程序内部加载 LV2 插件。

名为 `安全启动` 的通知会告诉你这一点。你的工程和其他设置不会被改动。

如果你想有意进行安全启动，例如查明是哪个插件让启动中止，请运行：

```
LYNX.exe --safe-mode
```

这个选项在每个系统上都一样。见[命令行](/wiki/command-line/)。

### 安全启动也没能完成

如果安全启动也提前中止，下一次就是**干净启动**。LYNX SHARE 会把设置文件移到设置文件夹内一个名为 `Settings before the clean start <date>` 的文件夹中，然后像在新电脑上那样启动。不会删除任何东西。你的语言、已完成的设置、崩溃记录、备份和工程都留在原处。

提示信息会说明最近两次启动没有完成。要找出导致问题的文件，请一次一个地把文件从新文件夹复制回来，每复制一个就启动一次 LYNX SHARE。如果干净启动仍然不行，请[报告问题](#report-a-problem)并附上崩溃文件。

### 让 LYNX SHARE 打不开的工程

如果是某一个工程导致崩溃，请使用 `文件 › 不加载第三方插件打开...`。每个插件都会保留它的设置。见[插件](/wiki/plugins/)。

## 声音

### 没有声音，或音频设备不对

1. 打开 `选项 › 音频设置...`。
2. 选择一个驱动。
3. 选择一个输出设备。

| 系统 | 驱动 |
|---|---|
| Windows | Windows Audio (WASAPI)、DirectSound、ASIO 和内置的 LYNX ASIO 驱动 |
| macOS | Core Audio |
| Linux | PipeWire（原生）、JACK 和 ALSA。首次启动时，LYNX SHARE 会打开其中第一个有设备的驱动 |

ASIO 是 Windows 的驱动模型，只存在于 Windows 上。`选项 › 设置向导（语言、音频、插件文件夹）...` 也会测试音频设备。见[音频设置](/wiki/audio-setup/)。

ASIO4ALL 会按程序路径为每个程序分别保存自己的设备选择。新安装的 LYNX SHARE，或放在另一个文件夹中的新版本，可能会以 ASIO4ALL 自行选择的设备启动，而那往往不是你的声卡。如果使用 ASIO4ALL 时听不到任何声音，请点击 `驱动程序设置...`，在那里打开你的声卡（并关闭其他设备）。

### Linux：声音断断续续

音频线程应以实时优先级运行。

1. 打开 `选项 › 音频设置...`，查看 `状态`。它显示线程是否获得了实时优先级。
2. 如果没有，请安装 rtkit（`sudo apt install rtkit`、`sudo dnf install rtkit` 或 `sudo pacman -S rtkit`），或者像 JACK 的配置那样，把你自己加入带有实时限制的 `音频` 组。
3. 注销后重新登录。

详情见 [LINUX.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/docs/LINUX.md)。

### 声音有爆音或中断

LYNX SHARE 会统计每一次中断（缓冲区欠载），并说明原因。把鼠标指向工具栏中的 `CPU` 表，或打开 `工具 › 插件性能监视器...`。CPU 百分比旁边的红色数字就是次数。

提示会说明最近一次中断的原因：

| 原因 | 含义 | 可以尝试 |
|---|---|---|
| 处理耗时超过缓冲区 | 一块音频的计算时间超过了它本身的时长。提示会指出这一块中最慢的通道或效果器 | 在 `选项 › 音频设置...` 中加大缓冲区，冻结该通道，或调低插件的质量 |
| 处理接近缓冲区的极限 | 中断前后负载接近 100 % | 加大缓冲区，或冻结最重的通道 |
| 驱动或系统延迟 | 负载保持较低时，驱动或系统来得太晚。不是插件造成的 | 加大缓冲区，尝试其他驱动（在 Windows 上用接口的 ASIO 驱动），在 Linux 上检查实时优先级（见上文） |

每次中断还会写入设置文件夹中的 `audio-glitches.log`，记录设备、缓冲区和最重的通道。

## 插件

### 插件崩溃

大多数插件崩溃只会让该插件停止：效果器被旁通，乐器静音，LYNX SHARE 和工程继续运行。随后 `插件崩溃` 提示会提供：

- `重新加载`，用上次保存或备份时的设置重新启动插件。
- `始终在独立进程中运行<plugin>`，让它在自己的进程中重新启动，现在以及在所有工程中都是如此。那里的崩溃不会拖垮 LYNX SHARE。在独立进程中的插件会在自己的窗口中打开（不能停靠）。

插件窗口会在编辑器的位置显示同样的两个按钮。`选项 › 插件管理器...` 在 `独立进程` 列中列出始终在独立进程中运行的插件；点击方框可开关。

要让每个插件都在自己的进程中运行：

1. 打开 `选项 › 常规设置...`。
2. 打开 `在独立进程中运行插件（防止插件崩溃影响LYNX SHARE）`。
3. 重新打开工程。

在自己进程中崩溃或停止响应的插件会被静音。保存工程并重新打开，即可再次加载该插件。见[第三方插件](/wiki/plugins/)。

### 插件不在列表中

1. 选择 `选项 › 扫描插件`。
2. 如果仍然缺失，请打开 `选项 › 插件管理器...`，单击 `插件文件夹...`，添加该插件所在的文件夹。
3. 查看 `失败` 标签页。扫描失败的插件文件会被跳过。在 Windows 上，原因记录在 `%APPDATA%\LYNX\scan-failures.log` 中。
4. 单击 `全部重新扫描...` 可再次尝试失败的文件。

### 工程用到了未安装的插件

效果器会被作用相同的 LYNX SHARE 效果器替代，其设置会保留在工程中。`帮助 › 缺失的文件...` 会列出缺失的内容。见[内置乐器和效果器](/wiki/built-in/)。

### 视频在 Linux 上不工作

视频轨道和 `Export with video` 需要 FFmpeg。LYNX SHARE 会告诉你如何安装它。

## 崩溃报告

![下次启动时显示的崩溃报告询问，带有 Send、Show what will be sent 和 Don't send](/assets/img/wiki/crash-report.webp)

崩溃报告需要你主动选择加入。崩溃或卡死之后，下次启动时会询问是否发送报告。

| 命令 | 作用 |
|---|---|
| `显示将要发送的内容` | 显示确切的文字 |
| `改为在GitHub上报告` | 打开 GitHub 的问题表单，内容已预先填好。文件需要你自己附上 |
| `打开报告所在的文件夹` | 在你的电脑上显示报告文件 |
| `Include file names (projects, samples)` | 关闭时，只发送每个文件的扩展名 |
| `始终发送，不再询问` | 以后发送报告时不再询问 |

`选项 › 常规设置...` 中的 `崩溃报告` 可设为 `Ask`（默认）、`始终发送` 或 `从不发送`。

报告包含 LYNX SHARE 版本、操作系统、CPU、显卡及其驱动、屏幕尺寸、音频驱动和设备、崩溃或卡死文件、本次会话的最后 60 步，以及所加载的第三方插件的名称和版本。

它不包含音频、工程、采样、你的电脑名或你的用户名。服务器不保存 IP 地址。已发送的 id 列在设置文件夹里的 `crash-reports\sent.log` 中。要删除某份报告，请带上它的 id 提交一个 issue。完整文本见[隐私政策](https://github.com/Ka1-S/LYNX-SHARE/blob/main/PRIVACY.md)。

## 报告问题

![报告问题窗口：一个描述框、一个可选的电子邮件地址和 Send 按钮](/assets/img/wiki/report-problem.webp)

1. 选择 `帮助 › 报告问题...`。
2. 描述发生了什么。电子邮件地址是可选的，想收到回复时再填。
3. 如果问题是崩溃，请保持勾选 `附上最新的崩溃/卡死文件和本次会话的步骤`。
4. 单击 `显示将要发送的内容` 检查文字。
5. 单击 `发送`。在此之前不会发送任何内容。

你也可以在 [github.com/Ka1-S/LYNX-SHARE/issues](https://github.com/Ka1-S/LYNX-SHARE/issues) 提交 issue。

## 须知

- 崩溃之后，你的工程备份副本在 LYNX SHARE 的自动保存文件夹中。
- 如果崩溃与某个插件有关，询问中会提议今后让该插件在独立进程中运行。
- 设置文件夹在 Windows 上是 `%APPDATA%\LYNX`，在 macOS 上是 `~/Library/Application Support/LYNX`，在 Linux 上是 `~/.config/LYNX`。

## 相关

- [音频设置](/wiki/audio-setup/)
- [第三方插件](/wiki/plugins/)
- [安装](/wiki/install/)
- [常见问题](/faq/)
- [崩溃保护](/why/#crash)
- [性能提示](/wiki/performance-tips/)
- [支持本项目](/wiki/support/)
