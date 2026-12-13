---
source: 55d17b6da5
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Remote API 是一个供脚本、编辑器和其他程序使用的小型本地接口。有了它，你电脑上的程序可以读取打开的工程、播放和停止、更改速度，并编辑样式、通道、插件和播放列表。它是为自己编写工具的人准备的。你制作音乐并不需要它。

它默认关闭，并且与把旋钮和 MIDI 控制器绑定在一起的[控制器关联](/wiki/midi-controllers/)不是一回事。

## 打开它

1. 打开 `选项 › 常规设置...`。
2. 在 `远程控制` 部分，勾选 `允许此电脑上的其他应用控制 LYNX（远程 API）`。
3. 它下面的那一行会显示 `远程控制已启用 — 本地客户端可以读取和编辑此项目。`

取消勾选即可停止。监听随即关闭，让程序找到它的那个文件也会被删除。替你启动 LYNX SHARE 的程序可以改为设置 `LYNX_CONTROL_ENABLED=1`。

## 它的安全性

- 它只在 `127.0.0.1`，也就是你自己的电脑上监听。网络上的任何东西都无法访问它。见[隐私与离线模式](/wiki/privacy-offline/)。
- 程序必须证明它知道一个密钥，LYNX SHARE 每次启动监听时都会把这个密钥写入设置文件夹中的一个私有文件（`control/connection.json`）。只有你自己的用户可以读取该文件。请把它当作密码对待：绝不要把它粘贴到聊天或提示词中。
- 编辑工程的程序必须说明它读取的是哪个工程、哪个修订版本。如果在此期间你更改了某些内容，编辑会被拒绝，返回代码 `changed`，并且不会写入任何内容。
- 当你在录音，或鼠标按住某个控件时，更改会被拒绝。对样式、通道、插件和播放列表的大多数编辑也要求播放处于停止状态。
- 每次被接受的编辑都是[撤销历史](/wiki/undo-history/)中的一步，所以你可以撤销它。

## 给开发者

完整的说明在 [docs/REMOTE_CONTROL.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/docs/REMOTE_CONTROL.md) 中：握手、每个操作、限制和错误代码。源码中的 `examples/remote_control.py` 是一个只使用 Python 标准库的客户端。默认情况下它只读取状态。

## 相关

- [MIDI 控制器](/wiki/midi-controllers/)
- [设置](/wiki/settings/)
- [命令行](/wiki/command-line/)
