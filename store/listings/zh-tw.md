# Store listing — 繁體中文 (zh-tw)

<!-- Format: see en-us.md. Traditional Chinese; Partner Center may list it as zh-hant / zh-tw. -->

## Title

LYNX SHARE

## Short description

免費開源的DAW，一個程式提供三種工作流程：FL Studio風格的模式（Channel Rack、Piano Roll、Playlist、Mixer）、Ableton Live風格的片段啟動，以及BandLab和FL Studio Mobile風格的簡易單一視窗模式。可開啟.flp（含壓縮檔）、.als、.flm、.dawproject、GarageBand的.band和BandLab的.blx專案、Tracker模組和MIDI檔案，並可匯出.flp、.als、.dawproject、.flm和MIDI檔案。

## Description

LYNX SHARE是一款免費開源的數位音訊工作站，用來製作節拍和歌曲。它在一個程式裡提供三種工作流程，可隨時切換，不會改變專案：

• FL Studio風格的模式（預設）：帶步進音序器的Channel Rack、模式、Piano Roll、帶編曲的Playlist，以及帶插入、傳送和側鏈的Mixer。
• Ableton Live風格的片段啟動：片段和場景的格線、工作階段混音器，以及片段檢視和裝置檢視。
• 簡易工作流程，把BandLab易上手的單一視窗風格和FL Studio Mobile的工作方式結合在一起：音軌和時間軸、循環、打擊墊和快速錄音，還有引導式的第一首歌。

第一次啟動會詢問你來自哪裡，並開啟相應的版面。

它的設計目標是保持輕快。

• 輕巧：無鎖音訊引擎將軌道與混音軌分散到所有 CPU 核心，自動略過閒置的軌道，長音訊則直接從硬碟串流讀取。
• 完整：超過 100 款內建樂器與效果器——合成器（波表、FM，以及LYNX Model的敲擊樂器物理模型）、鼓機、取樣器、EQ、壓縮器、限幅器、殘響、延遲、音準修正、視覺化工具等等——外加可作用於任何旋鈕的調變器（LFO、包絡跟隨器、步進音序器等）。
• 你的外掛：支援 VST3、CLAP 與 VST2 樂器和效果器，每個外掛都可選擇在獨立的沙箱程序中執行，外掛當掉也不會拖垮整個工作階段。
• 你的專案：開啟FL Studio專案（.flp，也可以是壓縮檔），包括模式、音符、混音器、自動化和取樣；開啟並儲存Ableton Live 11/12組合（.als），包括Session片段；開啟並儲存DAWproject檔案（.dawproject），可用於Bitwig、Studio One、Cubase等應用程式；可匯出.flp回到FL Studio，也可為FL Studio Mobile儲存.flm副本，並可匯出MIDI檔案；可匯入FL Studio Mobile專案（.flm，部分支援）、GarageBand專案（.band，部分支援）、BandLab專案（.blx，部分支援）、LMMS專案（.mmp、.mmpz，部分支援）和MIDI檔案。DirectWave、SoundFont、GigaStudio（.gig）、未受保護的Kontakt（.nki）、Decent Sampler（.dspreset）和Logic EXS24（.exs）樂器會作為DirectWave通道開啟，影片檔案可以放到播放清單上，並與混音一起匯出。LYNX SHARE 不能開啟Bitwig自己的.bwproject檔案，請在Bitwig中匯出DAWproject。
• Tracker 模組：.mod、.xm、.s3m 和 .it 檔案連同取樣、模式和速度一起開啟，內建的追蹤器可以編輯音符。
• 更快地編排：用於整段歌曲部分的段落軌、自帶音符的軌道片段、可隱藏或停用軌道以節省 CPU、能找到每個動作的指令搜尋，以及並排開啟兩個專案並可在其間複製貼上。
• 一起做音樂：把專案作為一個檔案傳出，或與最多三位朋友即時編輯，端對端加密。
• 音訊編輯：Melodyne等ARA 2外掛可直接在音訊片段上運作，複音音符編輯器可移動並重新調音和弦中的單一音符，音訊也可轉換為MIDI。
• 低延遲：支援 ASIO（包括適用於任何裝置的 LYNX SHARE 自家 ASIO 驅動程式）以及 WASAPI 共用與獨占模式。
• 錄製音訊與 MIDI（也支援 MPE）、編輯音訊、自動化任何參數，輸出為 WAV、FLAC、MP3、OGG、AIFF、M4A 或分軌（stems）。
• 取樣與預設：WAV（含提示點）、AIFF、FLAC、OGG、MP3、M4A 與 SFZ；外掛預設支援 .fst、.fxp、.fxb、.vstpreset 與 .lynxpreset。
• 離線可用：不需帳號，在你同意之前不會連線。
• 介面語言：繁體中文、簡體中文、英文、葡萄牙文、西班牙文、法文、德文、日文、韓文等 15 種語言。

不需帳號、沒有訂閱、沒有廣告，也沒有遙測。匿名工作階段計數器只是一個需要你自己開啟的開關，預設關閉。LYNX SHARE 是自由軟體（GNU AGPL-3.0），原始碼公開於 GitHub。

LYNX SHARE是獨立專案，與Image-Line或Ableton無關聯，也未獲其認可。FL Studio和FL Studio Mobile是Image-Line Software的商標；Ableton和Live是Ableton AG的商標。其他產品名稱是其各自所有者的商標。

LYNX SHARE 目前為 Beta 版：仍可能有些不夠完善之處，遇到問題請到 GitHub 回報。

## What's new

LYNX SHARE 0.1.35 在每一項引擎測試中都比 0.1.34 更快（200 軌測試專案每個取樣所需的指令減少 17 % 到 20 %），靜音現在幾乎不占資源。FL Studio 專案聽起來更接近 FL：速度自動化與 FL 的渲染相差不超過一個取樣，FL 的原生產生器按 FL 的呼叫方式渲染。新增：環繞聲 Master（5.1、7.1、7.1.4），帶 Surround Panner 和多聲道匯出；REAPER 風格的剃刀編輯；鋼琴捲簾中 FL Studio 的 Infinite notes 和 Porta；每個效果器的 Delta listen；通道機架每列的步長；效果前的音量自動化；抑制齒音和電平匹配片段；新的調、速度和和弦偵測器；以及面向手機和 OSC 應用程式的選用遠端控制。「波封/樂器」和「雜項功能」頁面以及外掛視窗的三個分頁都是 FL Studio 的。工具列中的搜尋欄和佈局切換、能尋找外掛的命令面板以及說明 › 工作方式，讓你更容易找到 LYNX 能做什麼。匯出到 FL Studio 會連同自動化寫出 FL 自己的效果器。現在可以開啟 Decent Sampler 和 EXS24 樂器、Opus 和 WebM 音訊以及 Live 的二進位律動。外掛視窗立即開啟，繪製所需的工作更少，儲存也不再讓視窗卡住。根據你們的回報修正了很多問題，其中包括 Windows 上的 Synth1 和歌曲播放時的軌道靜音與獨奏，以及未安裝 FL Studio 時的 Sytrus。

LYNX SHARE 0.1.33 是一次功能版本。FL Studio 原生外掛不需安裝 FL Studio 即可發聲，原生效果器有了原廠預設集，Playlist 新增釘選軌道以及 Master 與返回軌列。另有：伸縮標記、M4A 與 AAC 取樣、DirectWave 中的 SoundFont、.gig 和 Kontakt .nki 樂器、FL Studio 的 Save as 視窗和效果開關，以及停止時佔用更少的 CPU。

## Features

1. 一個程式，三種工作流程：預設是FL Studio風格的模式，或Ableton Live風格的片段啟動，或BandLab和FL Studio Mobile風格的簡易工作流程
2. 開啟FL Studio（.flp及壓縮檔）、Ableton Live（.als）、FL Studio Mobile（.flm）、DAWproject、GarageBand、BandLab和LMMS專案、Tracker模組以及MIDI檔案；儲存為.flp、.als、.dawproject、.flm副本和MIDI檔案
3. 超過 100 款內建樂器與效果器
4. 支援 VST3、CLAP 與 VST2 外掛，可選擇在獨立程序中以沙箱執行
5. 低延遲音訊：ASIO、WASAPI 共用與獨占模式
6. 多核心引擎，在FL Studio的示範歌曲上比FL Studio佔用更少的CPU和記憶體（在一台電腦上測得）
7. 音訊與 MIDI 錄音、音訊編輯器、自動化片段
8. 輸出 WAV、FLAC、MP3、OGG、AIFF、M4A 與分軌
9. 支援繁體中文等 15 種介面語言
10. 免費開源（AGPL-3.0）：不需帳號、無廣告、無遙測
11. 支援託管ARA 2外掛、複音音符編輯器和音訊轉MIDI
12. 開啟 Tracker 模組（.mod、.xm、.s3m、.it），並在內建追蹤器中編輯音符
13. LYNX Model：馬林巴琴、顫音琴、木琴、鐘琴、管鐘和卡林巴琴的物理模型
14. 可作用於任何旋鈕的調變器：LFO、包絡跟隨器、ADSR、步進、隨機、巨集、按鍵追蹤和力度
15. 段落軌、隱藏和停用軌道，以及能找到每個指令的搜尋
16. 線上工作階段：與最多三位朋友即時編輯專案，端對端加密
17. 離線可用：不需帳號，在你允許之前不會連線

## Search terms

- DAW
- 編曲軟體
- 音樂製作
- 做Beat
- 音訊編輯
- MIDI音序器
- VST宿主

## Screenshot captions

- 01-workspace.png — LYNX SHARE 工作區：瀏覽器、Playlist、Piano Roll、Channel Rack 與 Mixer
- 02-playlist.png — 在 Playlist 中編排 Pattern、音訊與自動化
- 03-piano-roll.png — 在 Piano Roll 中寫旋律與和弦
- 04-mixer.png — 用 Insert、Send、側鏈與內建效果器混音
- 05-instruments-effects.png — 步進音序器、內建合成器與參數式 EQ
- 06-audio-editing.png — 在複音音符編輯器中逐一編輯和弦裡的音符，或在Melodyne等ARA 2外掛中開啟音訊片段
- 07-chord-helper.png — 和弦助手為選取的和弦推薦相關調性與借用和弦
- 08-drum-machine.png — 在簡易工作流程的BandLab風格鼓機中編排節拍
- 09-helix-plus.png — 波表合成器Helix與Helix+：第三個振盪器、顆粒與頻譜層、8個巨集、可繪製的LFO與效果器
- 10-song-lanes-tracker.png — 用於歌曲段落與和弦的段落軌和和弦軌、內建的追蹤器（Tracker），以及可驅動任意旋鈕的調變器
