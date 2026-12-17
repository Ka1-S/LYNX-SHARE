---
source: bdb709abb4
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
下面每個標題都是一個問題。如果你的問題不在其中，請依文末的說明回報。

## 啟動程式

### Windows：第一次啟動時 SmartScreen 發出警告

這個可執行檔還沒有程式碼簽章，所以第一次執行時 SmartScreen 可能會發出警告。

1. 點擊 `More info`。
2. 點擊 `Run anyway`。

安裝程式不需要管理員權限。

### macOS：「無法開啟」

這個應用程式沒有經過 Apple 公證，也沒有 Developer ID 簽章，所以第一次啟動需要多一個步驟。

1. 把 LYNX SHARE 拖到 `Applications`。
2. 對它按右鍵（Control 點擊），選擇 `開啟`。
3. 再點擊一次 `開啟`。

在 macOS 15 Sequoia 或更新版本上，先嘗試開啟一次，然後前往 `System Settings › Privacy & Security`，點擊 `Open Anyway`。或者在「終端機」中輸入：

```
xattr -dr com.apple.quarantine /Applications/LYNX.app
```

第一次錄音時，macOS 會要求麥克風存取權限。

### Linux：AppImage 無法啟動

LYNX SHARE 需要 x86_64 系統、glibc 2.35 或更新版本（Ubuntu 22.04、Debian 12、Fedora 36、最新的 Arch 或 Manjaro），以及 X11 或 XWayland。

1. 用下面的兩個指令，讓檔案可執行並執行它。
2. 如果仍然無法啟動，請安裝 libfuse2。套件在 Ubuntu 22.04 上是 `libfuse2`，在 Ubuntu 24.04 上是 `libfuse2t64`，在 Arch 上是 `fuse2`，在 Fedora 上是 `fuse-libs`。
3. 如果你不想安裝它，請改為下載 `.tar.gz`，解壓縮後執行 `./install.sh`。

```
chmod +x LYNX-*.AppImage
./LYNX-*.AppImage
```

`./install.sh` 會把 LYNX SHARE 安裝到你使用者目錄的 `~/.local` 下，並附帶選單項目。`./install.sh --uninstall` 可將其移除。

### LYNX SHARE 沒有完成啟動

如果某次啟動在視窗準備好之前就結束了（當機、停止回應，或被系統結束），下一次啟動就是**安全啟動**。LYNX SHARE 會自動這麼做。你不需要做任何事，安全啟動之後的那一次會是正常啟動。

安全啟動會略過啟動時從上一個工作階段和你的外掛讀取的內容：

- 啟動專案：改為開啟空白的預設專案。你在命令列中指定的檔案，會在不載入其第三方外掛的情況下開啟；
- 起始頁；
- 主視窗儲存的位置和大小，以及面板版面。這兩個檔案都會保留，並在[設定資料夾](/wiki/install/)中改名為 `main-window (before safe start).txt` 和 `workspace (before safe start).txt`，且不會被讀取；
- 啟動時的外掛掃描，以及程式內部 LV2 外掛的載入。

名為 `安全啟動` 的通知會告訴你這件事。你的專案和其他設定都不會被動到。

如果你想刻意進行安全啟動，例如要找出是哪個外掛讓啟動中斷，請執行：

```
LYNX.exe --safe-mode
```

這個選項在每個系統上都相同。請參閱[命令列](/wiki/command-line/)。

### 安全啟動也沒有完成

如果安全啟動也提早中止，下一次就是**全新啟動**。LYNX SHARE 會把設定檔移到設定資料夾內名為 `Settings before the clean start <date>` 的資料夾，並像在新電腦上一樣啟動。不會刪除任何東西。你的語言、已完成的設定、當機記錄、備份和專案都留在原處。

訊息會說明最近兩次啟動都沒有完成。若要找出造成問題的檔案，請一次一個從新資料夾把檔案複製回去，每次都啟動一次 LYNX SHARE。如果全新啟動仍然無法運作，請[回報問題](#report-a-problem)並附上當機檔案。

### 讓 LYNX SHARE 無法開啟的專案

如果是某一個專案會造成當機，請使用 `檔案 › 不載入第三方外掛開啟...`。每個外掛都會保留自己的設定。請參閱[外掛](/wiki/plugins/)。

## 聲音

### 沒有聲音，或音訊裝置不對

1. 開啟 `選項 › 音訊設定...`。
2. 選擇驅動程式。
3. 選擇輸出裝置。

| 系統 | 驅動程式 |
|---|---|
| Windows | Windows Audio (WASAPI)、DirectSound、ASIO 和內建的 LYNX ASIO 驅動程式 |
| macOS | Core Audio |
| Linux | PipeWire（原生）、JACK 和 ALSA。第一次啟動時，LYNX SHARE 會開啟其中第一個有裝置的 |

ASIO 是 Windows 的驅動程式模型，只存在於 Windows。`選項 › 設定精靈（語言、音訊、外掛資料夾）...` 也會測試音訊裝置。請參閱[音訊設定](/wiki/audio-setup/)。

ASIO4ALL 會依程式路徑為每個程式分別保存自己的裝置選擇。新安裝的 LYNX SHARE，或放在另一個資料夾中的新版本，可能會以 ASIO4ALL 自行選擇的裝置啟動，而那往往不是你的音訊介面。如果使用 ASIO4ALL 時聽不到任何聲音，請點選 `驅動程式設定...`，在那裡開啟你的音訊介面（並關閉其他裝置）。

### Linux：聲音斷斷續續

音訊執行緒應以即時優先權執行。

1. 開啟 `選項 › 音訊設定...` 並查看 `狀態`。它會顯示執行緒是否取得了即時優先權。
2. 如果沒有，請安裝 rtkit（`sudo apt install rtkit`、`sudo dnf install rtkit` 或 `sudo pacman -S rtkit`），或者像 JACK 的設定那樣，把自己加入帶有即時限制的 `音訊` 群組。
3. 登出後再登入。

詳細資訊見 [LINUX.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/docs/LINUX.md)。

### 聲音有爆音或中斷

LYNX SHARE 會統計每一次中斷（緩衝區欠載），並說明原因。把滑鼠指向工具列中的 `CPU` 表，或開啟 `工具 › 外掛效能監視器...`。CPU 百分比旁邊的紅色數字就是次數。

提示會說明最近一次中斷的原因：

| 原因 | 含義 | 可以嘗試 |
|---|---|---|
| 處理耗時超過緩衝區 | 一塊音訊的計算時間超過了它本身的長度。提示會指出這一塊中最慢的通道或效果器 | 在 `選項 › 音訊設定...` 中加大緩衝區，凍結該通道，或調低外掛的品質 |
| 處理接近緩衝區的極限 | 中斷前後負載接近 100 % | 加大緩衝區，或凍結最重的通道 |
| 驅動程式或系統延遲 | 負載保持較低時，驅動程式或系統來得太晚。不是外掛造成的 | 加大緩衝區，嘗試其他驅動程式（在 Windows 上用介面的 ASIO 驅動程式），在 Linux 上檢查即時優先權（見上文） |

每次中斷還會寫入設定資料夾中的 `audio-glitches.log`，記錄裝置、緩衝區和最重的通道。

## 外掛

### 外掛當掉

大多數外掛崩潰只會讓該外掛停止：效果器被旁通，樂器靜音，LYNX SHARE 和專案繼續執行。隨後 `外掛崩潰` 提示會提供：

- `重新載入`，用上次儲存或備份的設定重新啟動外掛。
- `始終在獨立處理程序中執行<plugin>`，讓它在自己的處理程序中重新啟動，現在以及在所有專案中都是如此。那裡的崩潰不會拖垮 LYNX SHARE。在獨立處理程序中的外掛會在自己的視窗中開啟（不能停靠）。

外掛視窗會在編輯器的位置顯示同樣的兩個按鈕。`選項 › 外掛管理器...` 在 `獨立處理程序` 欄中列出始終在獨立處理程序中執行的外掛；按一下方框可開關。

要讓每個外掛都在自己的處理程序中執行：

1. 開啟 `選項 › 一般設定...`。
2. 開啟 `在獨立處理程序中執行外掛（防止外掛崩潰影響LYNX SHARE）`。
3. 重新開啟專案。

在自己處理程序中當掉或停止回應的外掛會被靜音。請儲存專案並重新開啟，才能再次載入該外掛。請參閱[第三方外掛](/wiki/plugins/)。

### 外掛不在清單中

1. 選擇 `選項 › 掃描外掛`。
2. 如果仍然找不到，請開啟 `選項 › 外掛管理器...`，點擊 `外掛資料夾...`，加入外掛所在的資料夾。
3. 查看 `失敗` 分頁。掃描失敗的外掛檔案會被略過。在 Windows 上，原因記錄在 `%APPDATA%\LYNX\scan-failures.log` 中。
4. 點擊 `全部重新掃描...`，重試失敗的檔案。

### 專案用到未安裝的外掛

效果器會被角色相同的 LYNX SHARE 效果器取代，其設定仍保留在專案中。`說明 › 缺失的檔案...` 會列出缺少的內容。請參閱[內建樂器與效果器](/wiki/built-in/)。

### 影片在 Linux 上無法使用

影片軌道和 `Export with video` 需要 FFmpeg。LYNX SHARE 會告訴你如何安裝。

## 崩潰報告

![下次啟動時顯示的崩潰報告詢問，有 Send、Show what will be sent 和 Don't send](/assets/img/wiki/crash-report.webp)

崩潰報告需要你主動同意。崩潰或停止回應之後，下次啟動時會詢問是否傳送報告。

| 指令 | 作用 |
|---|---|
| `顯示將要傳送的內容` | 顯示確切的文字 |
| `改為在GitHub上報告` | 開啟 GitHub 的問題表單，並預先填好內容。檔案需由你自己附上 |
| `開啟報告所在的資料夾` | 在你的電腦上顯示報告檔案 |
| `Include file names (projects, samples)` | 關閉時，每個檔案只傳送副檔名 |
| `始終傳送，不再詢問` | 之後的報告不再詢問，直接傳送 |

`選項 › 一般設定...` 中的 `崩潰報告` 可設為 `Ask`（預設）、`始終傳送` 或 `從不傳送`。

報告包含 LYNX SHARE 版本、作業系統、CPU、顯示卡及其驅動程式、螢幕尺寸、音訊驅動程式和裝置、崩潰或停止回應檔案、工作階段的最後 60 個步驟，以及已載入的第三方外掛的名稱和版本。

報告不包含音訊、專案、取樣、你的電腦名稱或使用者名稱。伺服器不儲存 IP 位址。已傳送的 id 列在設定資料夾的 `crash-reports\sent.log` 中。若要刪除某份報告，請附上它的 id 開一個問題。完整文字見[隱私權政策](https://github.com/Ka1-S/LYNX-SHARE/blob/main/PRIVACY.md)。

## 報告問題

![「報告問題」視窗：說明框、選填的電子郵件地址和 Send 按鈕](/assets/img/wiki/report-problem.webp)

1. 選擇 `說明 › 報告問題...`。
2. 描述發生了什麼事。電子郵件地址是選填的，想收到回覆時再填。
3. 如果問題是崩潰，請保持勾選 `附上最新的崩潰/停止回應檔案和本次工作階段的步驟`。
4. 點擊 `顯示將要傳送的內容` 檢查文字。
5. 點擊 `傳送`。在此之前不會傳送任何東西。

你也可以到 [github.com/Ka1-S/LYNX-SHARE/issues](https://github.com/Ka1-S/LYNX-SHARE/issues) 開一個問題。

## 須知

- 崩潰之後，專案的備份副本在 LYNX SHARE 的自動儲存資料夾中。
- 如果崩潰與某個外掛有關，詢問視窗會提供從現在起讓該外掛在獨立處理程序中執行的選項。
- 設定資料夾在 Windows 上是 `%APPDATA%\LYNX`，在 macOS 上是 `~/Library/Application Support/LYNX`，在 Linux 上是 `~/.config/LYNX`。

## 相關內容

- [音訊設定](/wiki/audio-setup/)
- [第三方外掛](/wiki/plugins/)
- [安裝](/wiki/install/)
- [FAQ](/faq/)
- [崩潰防護](/why/#crash)
- [效能小訣竅](/wiki/performance-tips/)
- [支持這個專案](/wiki/support/)
