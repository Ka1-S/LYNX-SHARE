---
source: 2ade46d778
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![設定視窗的音訊頁面，尚未選擇輸出裝置](/assets/img/wiki/settings-audio.webp)

設定視窗的音訊頁面用來選擇聲音從哪裡輸出，以及錄音從哪裡輸入。用 `選項 › 音訊設定...` 開啟。設定精靈（`選項 › 設定精靈（語言、音訊、外掛資料夾）...`）也會測試音訊輸出。

## 讓聲音出來

1. 開啟 `選項 › 音訊設定...`。
2. 選一個 `驅動程式`。方塊下方的說明會告訴你這個驅動程式適合做什麼。
3. 選一個 `輸出裝置`。
4. 按一下 `播放測試音`。
5. 看 `狀態` 區段。它會顯示正在執行的驅動程式、取樣率和輸出延遲，或是 `未開啟音訊裝置：請選擇輸出裝置。`

## 驅動程式

`驅動程式` 方塊列出系統上的驅動程式類型。

| 系統 | 驅動程式 | 作用 |
|---|---|---|
| Windows | Windows Audio (shared) | 其他程式仍然有聲音。Windows 以固定的間隔混合所有程式，所以緩衝區不能小於這個間隔 |
| Windows | Windows Audio (shared, low-latency period) | 仍是共享，但會要求 Windows 使用較短的混合週期。只有部分驅動程式支援 |
| Windows | Windows Audio (exclusive, lowest latency) | LYNX SHARE 獨佔裝置。播放時其他程式會沒有聲音 |
| Windows | DirectSound (legacy) | Windows 的舊式音訊路徑，延遲很高。其他方式都不行時才用 |
| Windows | ASIO | 低延遲驅動程式。廠商的 ASIO 驅動程式可搭配自家裝置使用 |
| Windows | LYNX ASIO (built in) | LYNX SHARE 自己的 ASIO 驅動程式，適用任何裝置，可播放也可錄音。`驅動程式設定...` 用來選擇共享或獨佔模式以及裝置 |
| macOS | Core Audio | 系統自己的音訊，與其他程式共用 |
| Linux | PipeWire (native) | LYNX SHARE 直接與 PipeWire 溝通。`System default` 會跟隨系統聲音設定中選的輸出 |
| Linux | JACK / PipeWire | 用於執行中的 JACK 伺服器，或搭配 `pipewire-jack` 的 PipeWire |
| Linux | ALSA | 直接與音效卡溝通。`default` 或 `pipewire` 會共用裝置，`hw:` 裝置則讓 LYNX SHARE 獨佔音效卡 |

在 Linux 上，第一次啟動時會開啟 PipeWire、JACK、ALSA 之中第一個有裝置的。儲存過的選擇會保留。

`JACK / PipeWire` 需要執行中的 JACK 伺服器（jackd 或 jackdbus），或搭配 `pipewire-jack` 的 PipeWire。若要直通音效卡以獲得最低延遲，請選 `ALSA` 和一個 `hw:` 裝置。Linux 指南 [docs/LINUX.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/docs/LINUX.md) 有詳細說明：即時優先權的設定、Flatpak 的注意事項（它沒有獨立的 JACK 用戶端），以及 LYNX SHARE 在 PipeWire 工具中的顯示方式。

## 頁面上的設定

| 設定 | 作用 |
|---|---|
| `驅動程式` | 驅動程式類型，見上表 |
| `輸出裝置` | Master 的播放位置 |
| `輸入裝置` | 音訊錄音和混音器插入軌輸入的來源。預設為 `（無）` |
| `取樣率` | 裝置提供的取樣率 |
| `緩衝區大小` | 裝置提供的大小，每個都附有以毫秒表示的延遲。緩衝區越小，彈奏時反應越快。越大則讓 CPU 有更多餘裕，爆音也更少 |
| `驅動程式設定...` | 開啟驅動程式自己的視窗（ASIO 驅動程式） |
| `播放測試音` | 透過輸出裝置播放測試音 |
| `錄製輸入音訊` | 沒有任何插入軌預備錄音時，把前兩個輸入聲道錄進新的插入軌 |
| `檔案格式` | 錄音為 WAV 24 位元或 WAV 32 位元浮點，取樣率與裝置相同 |
| `測量往返延遲` | 透過導線或回路，從 `Ping輸出` 向 `Ping輸入` 播放 8 個節拍聲，並測量延遲，讓錄音落在你彈奏的位置 |
| `微調（取樣）` | 移動每一個新的錄音。正值表示在播放清單上更早 |
| `節拍器軌道` | 節拍器所經過的混音器軌道。`---` 代表 Master。節拍聲絕不會出現在匯出檔中 |
| `走帶時播放被截斷的音符` | 播放跨越起始位置的音符 |
| `走帶時重設外掛` | 播放開始或跳轉時清除效果器的尾音 |

## 預先渲染

`提前算繪（小緩衝區下更省 CPU）` 預設為開啟。它位於音訊頁面的 `CPU` 區段，與 `智慧停用` 和多執行緒選項放在一起。它是 LYNX SHARE 的額外功能，不是 FL Studio 的設定。

小的緩衝區適合演奏，但留給電腦處理每一小段聲音的時間非常少。負載重的專案因此可能出現爆音，即使平均負載其實很低。預先渲染給較慢的部分更多餘裕。

開啟時，專案中沒有人即時演奏的部分會稍微提早在另一個執行緒上渲染，並放進等候佇列。音訊回呼（音效裝置所呼叫的程式碼）就只需要播放即時的部分，再混入已經準備好的內容。聲音與關閉時逐位元相同。它只改變工作完成的時間點。

有些東西一律維持即時，所以你會馬上聽到：

- 有音訊輸入、硬體輸出或硬體插入的插入軌，以及正在錄音的插入軌
- 你正在演奏的通道：所選的通道、來自 MIDI 鍵盤的音符，以及你剛彈的任何東西
- Master，以及即時部分所送進去的一切，例如傳送
- 節拍器，以及顯示即時電平表的外掛視窗

其餘的部分，在播放中所做的更動會稍晚才聽到：旋鈕的移動、推桿的移動、你在樣式中編輯的音符，或外掛自己的視窗。最多約 25 ms。當你持續轉動旋鈕時，延遲會縮短到約一個緩衝區，停止後四分之一秒又會回升。

停止或在歌曲中跳轉，會丟掉已預先渲染的內容。離線匯出絕不會使用預先渲染。

如果你需要在大緩衝區下讓編輯在同一瞬間就聽到，或想拿某些東西與單純的即時路徑做比較，請把它關掉。如果你的專案在目前的緩衝區大小下已經運作良好，你不會看到差別。

目前螢幕上還沒有標記顯示預先渲染是否正在運作。

## 沒有聲音時

- 先看 `狀態`。如果沒有開啟任何裝置，請選擇輸出裝置。
- 試試別的驅動程式。在 Windows 上，`Windows音訊（共享）` 讓其他程式保有聲音，`DirectSound（舊版）` 則是在其他方式都失敗時使用。
- 檢查[混音器](/wiki/mixer/)裡的 Master 推桿，以及工具列上的 `主控` 旋鈕。
- 在 Pattern 模式下只會播放目前的樣式。如果它是空的，就聽不到聲音。按 `L` 切換到 Song 模式。
- 在 Linux 上，如果聲音斷斷續續，`狀態` 會顯示音訊執行緒是否取得了即時優先權。解決辦法在[疑難排解](/wiki/troubleshooting/)。

## 音訊裝置停止時

音訊介面可能在工作途中消失：USB 線被拔掉、驅動程式重新啟動，或系統移除了裝置。LYNX SHARE 會監看這種情況，不會讓你猜。

會發生的事：

1. LYNX SHARE 會顯示一則通知 `The audio device {name} stopped`，附上裝置的名稱。
2. 如果你正在錄音，錄音會停止，已錄的內容會保留。通知會這樣說：`Recording stopped and the take is kept.` 裝置消失之前寫進檔案的內容都在這次錄音裡。
3. 系統這時可能會切換到它的預設輸出。LYNX SHARE 不會把那視為你的選擇。
4. 當裝置再次出現在清單上時，LYNX SHARE 會以它原本的驅動程式、取樣率和緩衝區大小重新開啟它。大約每 2 秒嘗試一次，約 20 秒後放棄。第二則通知會說 `{name} is back: LYNX SHARE uses it again`。

如果在第一個裝置消失期間，你自己在 `選項 › 音訊設定...` 中選了另一個裝置，那個選擇會保留。LYNX SHARE 不會自行切換回去。

如果它沒有自動重新開啟：

- 檢查裝置是否出現在 `輸出裝置` 中。重新選擇它，並按一下 `播放測試音`。
- 試試換線和另一個 USB 連接埠；若是 MIDI 器材，則到 MIDI 頁面按 `重新整理裝置清單`。
- 若驅動程式需要重新啟動（例如更新之後），請在重新啟動驅動程式或電腦之後，再選一次該裝置。

MIDI 裝置也是同樣的思路。你稍後才插上的鍵盤，會出現在 `輸入裝置` 清單中，不需要重新啟動。

如果 LYNX SHARE 在開啟裝置時結束，例如因為驅動程式當住，下次啟動時會在關於非預期結束的訊息之後註明：`It stopped while the audio device {name} was opening, so LYNX SHARE started with the default device this time.` 等它的驅動程式正常之後，請在 `選項 › 音訊設定...` 中再選一次該裝置。[疑難排解](/wiki/troubleshooting/)有更多說明。

## 須知

- ASIO 只有 Windows 上才有。
- 使用 `Windows音訊（共享）` 時，最小的緩衝區就是系統的混合間隔。`驅動程式` 方塊下方的說明會給出你裝置的數值。要更低的延遲，請用獨佔模式或 ASIO 驅動程式。
- 使用 PipeWire 時，緩衝區範圍是 32 到 2048 個取樣，取樣率範圍是 44.1 到 192 kHz。如果 PipeWire 維持自己的取樣率，它會對 LYNX SHARE 的串流重新取樣。
- 使用 PipeWire 時，如果拔掉了某個指定的裝置，LYNX SHARE 會退回 `System default`，並保留緩衝區大小。
- 如果 PipeWire 開啟了裝置卻從不向 LYNX SHARE 要求音訊，一秒半後會有訊息提示。這發生在沒有執行工作階段管理員（WirePlumber）來連接音訊串流時。請啟動它，例如用 `systemctl --user start wireplumber`，或改選 ALSA。
- `狀態` 也會顯示音訊 CPU 負載，並統計中斷次數（緩衝區欠載）。開啟輸入時，它會顯示輸入延遲和往返延遲：如果 `測量往返延遲` 對目前的設定有結果，就顯示實測值，否則顯示驅動程式提供的數值。
- 不必開啟視窗也能列出驅動程式和裝置。請參閱[命令列](/wiki/command-line/)中的 `--devices`。

## 從 FL Studio 轉來：它的緩衝區選項

FL Studio 的音訊設定有四個緩衝區開關。LYNX SHARE 一個也沒有，原因如下：

| FL Studio | 在 LYNX SHARE 中 |
|---|---|
| `Mix in buffer switch`（ASIO） | 一律開啟：LYNX SHARE 在驅動程式的緩衝區切換內混音 |
| `Triple buffer`（ASIO） | 使用 `提前算繪（小緩衝區下更省 CPU）`（預設開啟）或更大的緩衝區。兩者都能在 CPU 接近滿載時避免爆音 |
| `Use hardware buffer`（主要音效驅動程式） | 從 Vista 起，Windows 就不再於硬體中混合 DirectSound |
| `Use 32-bit buffer`（主要音效驅動程式） | `Windows音訊` 和 ASIO 本來就以 32 位元浮點運作。`DirectSound（舊版）` 仍為 16 位元 |

## 相關頁面

- [設定](/wiki/settings/)
- [錄音](/wiki/recording/)
- [MIDI 控制器](/wiki/midi-controllers/)
- [疑難排解](/wiki/troubleshooting/)
- [效能小技巧](/wiki/performance-tips/)
- [送到外接器材](/wiki/hardware-outputs/)
