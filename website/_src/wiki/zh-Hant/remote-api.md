---
source: 55d17b6da5
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Remote API 是一個給腳本、編輯器和其他程式使用的小型本機介面。透過它，你電腦上的程式可以讀取開啟中的專案、播放和停止、更改速度，並編輯樣式、通道、外掛和播放清單。它是給自己撰寫工具的人使用的。做音樂不需要它。

它預設是關閉的，而且與把旋鈕連結到 MIDI 控制器的[控制器關聯](/wiki/midi-controllers/)不同。

## 開啟它

1. 開啟 `選項 › 一般設定...`。
2. 在 `遠端控制` 區段，勾選 `允許這台電腦上的其他應用程式控制 LYNX（遠端 API）`。
3. 它下方那一行會顯示 `遠端控制已啟用 — 本機用戶端可以讀取及編輯此專案。`

清除勾選即可停止它。監聽器隨即關閉，讓程式找到它的那個檔案也會被移除。替你啟動 LYNX SHARE 的程式可以改設定 `LYNX_CONTROL_ENABLED=1`。

## 它的安全之處

- 它只在 `127.0.0.1`，也就是你自己的電腦上監聽。網路上的任何東西都無法連到它。請參閱[隱私與離線模式](/wiki/privacy-offline/)。
- 程式必須證明它知道一個密鑰，LYNX SHARE 每次啟動監聽器時，都會把它寫進設定資料夾中的私人檔案（`control/connection.json`）。只有你自己的使用者能讀取該檔案。請把它當成密碼對待：絕不要把它貼進聊天或提示詞中。
- 編輯專案的程式必須說明它讀取的是哪個專案、哪個修訂版。如果這段期間你改了東西，編輯會被拒絕，並回傳代碼 `changed`，不會寫入任何內容。
- 當你正在錄音，或按住滑鼠在某個控制項上時，更動會被拒絕。大多數樣式、通道、外掛和播放清單的編輯，也需要播放處於停止狀態。
- 每一次被接受的編輯，都是[復原歷程](/wiki/undo-history/)中的一個步驟，所以你可以復原它。

## 給開發者

完整說明在 [docs/REMOTE_CONTROL.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/docs/REMOTE_CONTROL.md)：握手、每一個操作、限制和錯誤代碼。原始碼中的 `examples/remote_control.py` 是一個只使用 Python 標準函式庫的用戶端。預設情況下，它只讀取狀態。

## 相關頁面

- [MIDI 控制器](/wiki/midi-controllers/)
- [設定](/wiki/settings/)
- [命令列](/wiki/command-line/)
