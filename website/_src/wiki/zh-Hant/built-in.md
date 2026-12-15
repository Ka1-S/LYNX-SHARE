---
source: 37d38b692d
---
![快速新增面板：樂器在左，效果器在右，每項都標有內建或內建 FL 引擎](/assets/img/wiki/quickadd.webp)

LYNX SHARE 自帶樂器和效果器，所以專案不需要任何第三方外掛也能播放。內建的有三類：LYNX SHARE 原創（合成器、取樣器、SoundFont 播放器、鼓組、等化器、壓縮器、限制器、殘響、延時）、為播放 FL Studio 原生外掛設定而寫的引擎，以及替代知名第三方外掛的效果器。

每一個都在[目錄](/instruments-and-effects/)中有專屬頁面。`說明 › 內建外掛（線上清單）...` 會開啟清單，並顯示各引擎的狀態。

## 新增樂器和效果器

1. 按 `F6` 顯示通道機架。
2. 點擊最後一列下方的 `+ 新增通道` 方框，選擇一個樂器。選單按類別分組。
3. 按 `F9` 顯示混音器，選取該通道所輸出的插入軌。
4. 點擊效果器面板中的空插槽，選擇一個效果器。它的視窗會開啟。
5. 點擊插槽的名稱，可再次隱藏或顯示該視窗。

## 外掛選擇器

按 `F8` 開啟外掛選擇器。它會佔滿螢幕，以各自編輯器的圖片顯示每個產生器和效果器，類別則是底部的分頁。

| 指令 | 按鍵 | 作用 |
|---|---|---|
| 搜尋 | 直接輸入 | 把不符合的外掛調暗 |
| 逐一切換外掛 | `Up` / `Down` | 移動高亮 |
| 新增 | `Enter`、按兩下或按右鍵 | 產生器會成為新通道。效果器會放入所選的混音器插入軌 |
| 拖曳圖片 | | 拖到通道機架可新增通道，拖到某個通道上可取代其樂器，也可拖到混音器插入軌或插槽 |
| 關閉 | `Esc` 或 `F8` | 關閉選擇器，不新增任何東西 |

LYNX SHARE 自家外掛的圖片由 LYNX SHARE 在背景繪製。第三方外掛在編輯器開啟過一次之前，只會顯示一個寫有廠商名稱的素色方塊。

`編輯 › 快速新增面板...` 會改開一個純文字清單：樂器在左，效果器在右，輸入時即時篩選。`Tab` 切換清單，`Enter` 新增反白的項目。[瀏覽器](/wiki/browser/)的外掛資料庫（`Shift+F8`）則以樹狀結構列出同樣的外掛。

![瀏覽器的外掛資料庫，FL engines 資料夾已展開](/assets/img/wiki/browser-plugins.webp)

## 預設集

內建效果器的視窗標題列有一個預設集列。

| 控制項 | 作用 |
|---|---|
| 箭頭 | 上一個和下一個預設集 |
| 預設集名稱 | 開啟選單：`LYNX SHARE預設集`、`你的預設集`、（有的話）`FL Studio預設集`、`儲存預設集...` 和 `顯示預設集資料夾` |
| `A` / `B` | 兩組設定，方便比較。旁邊的按鈕會把你正在聽的那組複製到另一組 |

預設集名稱，以及 A 和 B 兩組設定，都會隨專案一起儲存。

## 「開啟 FL 的設定」是什麼意思

FL Studio 的原生外掛從不會被載入。LYNX SHARE 為每一個都準備了自己的引擎，由這個引擎讀取 FL 外掛儲存的設定。這適用於兩個地方：

- `.flp` 專案。每個 FL 產生器和效果器都會以 LYNX SHARE 引擎和儲存的設定開啟，控制項仍可編輯、可自動化。
- `.fst` 預設集。在瀏覽器中對合成器預設集按兩下可新增通道，也可以把效果器預設集拖到混音器插入軌上。對已有效果器的插槽按右鍵，可看到 `FL預設集`，列出在你的 FL Studio 安裝中找到的預設集。

每個引擎與原版的接近程度都會逐一標明，從 Exact 到 Placeholder。各等級的說明見[從 FL Studio 轉換](/wiki/coming-from-fl-studio/)。

## 需要你的 FL Studio 安裝的引擎

LYNX SHARE 不含任何 Image-Line 的程式碼、音訊或波形資料。有些引擎需要原版外掛所附的波形、取樣、脈衝響應或波表，它們在執行時從你自己的 FL Studio 安裝中讀取。沒有 FL Studio 時，它們會播放 LYNX SHARE 自己的資料集，因此能在任何電腦上執行，但聽起來與原版並不完全相同。這時 FL Keys 播放它自己的「Rhodes」、「Grand Piano」和「Roto Organ」；它的「mda Piano」需要 FL Studio。

| 類型 | 引擎 |
|---|---|
| 樂器 | FL Keys, DirectWave, BassDrum, Toxic Biohazard, FL Slayer, MiniSynth, Kepler, Transistor Bass, Sawer, Autogun, Fruity DrumSynth Live, BooBass, Harmor, Harmless, GMS, Morphine |
| 效果器 | Hardcore, Maximus, Soundgoodizer, Fruity Convolver, Distructor, Vocodex |

通道視窗的選單可以用 `使用 FL Studio 的資料` 和 `使用 LYNX SHARE 自己的資料` 在兩者之間切換通道使用的資料。FL Studio 的原廠預設集、Harmless 和 Harmor 的機架壓縮器類型，以及 Soundgoodizer 的預設集 A 到 D 需要安裝 FL Studio。

## 第三方外掛的替身

當專案用到某個未安裝的第三方效果器時，會由角色相同的 LYNX SHARE 效果器接手它的插槽：殘響換殘響，延時換延時。

- 插槽會顯示原外掛的名稱，並附上 LYNX SHARE 標記。
- 能讀取已儲存狀態時，會轉換其設定。否則替身從預設的預設集開始。
- 原外掛及其設定仍保留在專案中。安裝該外掛後，專案會再次以它開啟。
- 對替身插槽按右鍵並選擇 `旁通此專案的所有LYNX SHARE替代`，即可聽到沒有替身的專案。

這個開關是 `選項 › 一般設定...` 中的 `用LYNX SHARE對應外掛替代缺失的外掛`，預設為開啟。在新專案中，同樣的效果器位於空插槽選單的 `LYNX SHARE對應外掛` 下。

## 須知

- 缺少的樂器目前不會被替代。缺少的樂器外掛會變成依通道名稱選出的內建合成器。
- 原外掛參數的自動化會保留，但不會驅動替身。
- FLEX 包是加密的，不會被開啟。FLEX 通道會得到依其預設集名稱選出的合成器音色。
- 一個插入軌最多有 25 個效果插槽（顯示十列，清單可捲動）。

## 相關頁面

- [樂器與效果器目錄](/instruments-and-effects/)
- [第三方外掛](/wiki/plugins/)
- [通道機架](/wiki/channel-rack/)
- [混音器](/wiki/mixer/)
- [從 FL Studio 轉換](/wiki/coming-from-fl-studio/)
