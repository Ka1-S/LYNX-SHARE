---
source: a2d7cec7b3
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![Piano roll](/assets/img/pianoroll.webp)

Piano roll, geçerli pattern'deki tek bir kanalın notalarını gösterir; solda bir klavye, altta nota başına değerler için bir şerit bulunur. Göstermek veya gizlemek için `F7` tuşuna basın ya da [Channel rack](/wiki/channel-rack/)'te bir kanalın menüsünden `Piano Roll` seçeneğini seçin.

Araç çubuğundaki kanal kutusu hangi kanalı düzenlediğinizi seçer. Bu pattern'de notası olan kanallar işaretlidir. Kutunun üzerinde tekerlek, notası olan kanallar arasında gezinir, `Ctrl`+tekerlek hepsi arasında.

## Birkaç nota yazmak

1. Channel rack'te bir kanalın adına sağ tıklayın ve `Piano Roll` seçeneğini seçin.
2. Pencil için `P` tuşuna basın.
3. Nota eklemek için gridde tıklayın. Tuşu basılı tutup sürükleyerek yerleştirin.
4. Notayı uzatmak veya kısaltmak için ucunu sürükleyin.
5. Silmek için bir notaya sağ tıklayın.
6. Pattern'i duymak için `Space` tuşuna basın.

## Araçlar

![Piano roll'un araç çubuğu: kanal kutusu, araçlar ve snap kutusu](/assets/img/wiki/pianoroll-tools.webp)

Her aracın bir harf tuşu vardır. Harfler, klavyeden piyano (`Ctrl+T`) kapalıyken çalışır.

| Araç | Tuş | Ne yapar |
|---|---|---|
| Pencil | `P` | Tıklama nota ekler, sürükleme yerleştirir |
| Brush | `B` | Sürükleme bir nota dizisi boyar. `Shift` ile teker teker |
| Drum brush | `N` | Farenin altındaki tuşta grid hücresi başına bir vuruş |
| Eraser | `D` | Tıklama veya sürükleme siler |
| Mute | `T` | Tıklama veya sürükleme notaları susturur ya da sesini açar |
| Knife | `C` | Notaları boydan boya kesmek için bir çizgi sürükleyin, tıklama o noktadan keser |
| Lasso | `E` | Sürükleme bir seçim kutusu çizer. `Shift` ekler; değdiği ilk nota seçiliyse çıkarır |
| Zoom | `Z` | Tıklama yakınlaştırır, bir aralığı sürüklemek ona zoom yapar, sağ tık uzaklaştırır |
| Listen | `Y` | Tıklama veya sürükleme imlecin altındaki notaları çalar |

## Notalarla çalışmak

- Bir notayı taşımak için sürükleyin. `Shift`+sürükleme bir kopya yapar.
- Boyutunu değiştirmek için notanın ucunu sürükleyin. Başlangıcı da sürüklenebilir; son yerinde kalır.
- Sağ tık, her araçta bir notayı siler.
- Özelliklerini açmak için bir notaya çift tıklayın.
- Bir notanın üzerinde `Alt`+tekerlek velocity değerini değiştirir.
- `Ctrl`+sürükleme seçer. `Ctrl`+tıklama, FL Studio 2026'daki gibi yalnızca o notayı seçer; `Ctrl+Shift`+tıklama onu seçime ekler veya çıkarır.
- View menüsündeki `Shift, Çiz aracıyla da seçer ve yalnızca ekler (LYNX)` (varsayılan olarak kapalı), Pencil ile `Shift`+sürüklemenin bir seçim kutusu çizmesini ve `Shift`+tıklamanın bir notayı seçmesini sağlar.
- Snap'i yok saymak için sürüklerken `Alt` tuşunu basılı tutun. `Backspace` snap'i kapatır ve açar.
- Birden çok nota seçiliyken esnetme tutamacı onları zamanda esnetir veya sıkıştırır.

## Klavye ve cetvel

Bir sesi duymak için klavyedeki bir tuşa tıklayın. Tuşun daha sağına tıklamak daha yüksek çalar. Bir tuşa `Ctrl`+tıklama onun notalarını seçer. Klavyede orta tuşla sürüklemek tuşları daha uzun veya kısa yapar. Dikey zoom çarkı da aynısını yapar: zaman kaydırma çubuğunun ucundaki küçük kare. Yukarı veya aşağı sürükleyin ya da üzerinde fare tekerleğini kullanın.

Piano roll menüsündeki `Görünüm › Klavye stili`, `Düz tuşlar` ile geleneksel bir klavye çizen `Piyano tuşları (beyaz tuşlar arasında çizgiler)` arasında seçim yapar.

Konumu belirlemek için cetvele tıklayın. Cetvelde `Ctrl`+sürükleme, sağ tuşla sürükleme veya çift tıklayıp sürükleme bir zaman aralığındaki notaları seçer. `Shift`+sürükleme aralığı taşır; orada zaten bir aralık varken sağ tuşla sürükleme, onun yakın olan kenarını taşır. `Ctrl`+tekerlek zoom yapar, `Shift`+tekerlek kaydırır.

## Araç çubuğu

| Ayar | Ne yapar |
|---|---|
| Snap | "Main", ana araç çubuğundaki snap'i izler; ya da bu pencere için birini seçin. |
| Chord | Tıklama, tıklanan nota kök olacak şekilde seçilen akoru oluşturur. `Shift+N` tek notalara geri döner. Aynı liste, Piano roll menüsündeki `Akor damgası`'tir. |
| Scale | Bir gamın notalarını vurgular. Ayrı bir düğme, yeni ve taşınan notaları ve gelen MIDI'yi seçilen gama oturtur. Taşınan notalar o zaman gam adımlarıyla hareket eder, böylece bir akor gamda kalır; `Shift+Up` ve `Shift+Down` bir gam adımı hareket eder. |
| Slide (`S`) | Yeni notalar slide notası olur. Çalmakta olan aynı renkteki notalar onlara kayar (808 glide). Barındırılan bir eklentinin tek bir pitch tekerleği vardır, bu yüzden orada çalan her nota birlikte bükülür. |
| Ghost notes (`Alt+V`) | Diğer kanalların notalarını sizinkilerin arkasında gösterir. |
| Note color | Yeni notalar bu rengi alır. 16 tane vardır. |
| Follow | Pattern çalarken görünüm çalma imleciyle birlikte kayar. |
| Lane box | Alttaki şeridin neyi düzenleyeceğini seçer: Velocity, Pan, Fine pitch, Release, Mod X, Mod Y, Chance veya Velocity range. |

## Step edit: notaları tek tek girmek

Step edit, zamanlamanıza baskı yapmadan bir hattı bir MIDI klavyeden nota nota yazmanızı sağlar. Bas hatları ve akorlar için iyidir.

1. Bir kanal ve yazmak istediğiniz pattern'i seçin.
2. `Adım adım giriş` özelliğini `Ctrl+E` ile, araç çubuğu düğmesiyle ya da kayıt düğmesinin sağ tık menüsüyle açın. Transport durmuş olmalıdır.
3. Bir tuşa basın. Nota konuma, bir step uzunluğunda yazılır.
4. Tuşu bırakın. Konum bir step ilerler ve Piano roll'daki çalma imleci bir sonraki notanın nereye gideceğini gösterir.

Bir akor yazmak için tuşları birlikte basılı tutun. Hepsi aynı step'e düşer ve konum, her tuş bırakıldığında bir kez ilerler.

Aynı step'te aynı tuşa yeniden basmak notanın yerini alır, böylece yanlış bir nota kolayca düzeltilir. Şarkı çalarken step edit kenara çekilir ve normal kayıt devralır.

### Bir step ne kadar uzun?

Bir step, FL Studio'daki gibi araç çubuğunun ana snap'idir. `1/16` seçerseniz her nota bir onaltılık uzunluğunda olur ve konum bir seferde bir onaltılık ilerler. Ana snap'in kendi bir boyutu yoksa (örneğin none), bunun yerine Piano roll'un gridi kullanılır.

### Henüz olmayanlar

- Es giremezsiniz. FL Studio'nun bir step atlayan veya bir geri giden numpad tuşları LYNX SHARE'de henüz yok. Bir boşluk bırakmak için step edit'i kapatın, konumu taşımak için cetvele tıklayın ve yeniden açın.
- Nota uzunluğu veya bağlar için tuşlar yok. Bir notanın uzunluğunu sonradan Piano roll'da değiştirin.

Ayrıca bkz. [Notaları kaydetmek](/wiki/recording/#recording-notes).

## Chance ve velocity range

Her notanın bir Chance'ı ve bir Velocity range'i vardır. Chance, notanın her turda çalma olasılığıdır. Velocity range, velocity'sinin notanın velocity'si ile o velocity artı range arasında değişmesini sağlar. Bunları düzenlemek için lane box'ta `Olasılık` veya `Velocity aralığı (LYNX)` seçin. Piano roll menüsündeki `Araçlar › Olasılık (LYNX)`, seçili notaları hepsi ya da yalnızca biri çalacak şekilde gruplar ve `Olasılığı ve velocity aralığını sıfırla` içerir.

## Nota araçları

Piano roll'un `Araçlar` menüsü FL Studio'nun nota araçlarını diyalog olarak açar. Seçili notalar üzerinde, hiçbiri seçili değilse tüm notalar üzerinde çalışırlar. Bazıları:

| Araç | Tuş | Ne yapar |
|---|---|---|
| Limit | `Alt+K` | Notaları oktav oktav bir tuş aralığına taşır, sonra kırpar. `Ton / gam kısıtlaması` altında notaları bir ana tuşta ve FL Studio'nun akorlarından veya gamlarından birinde tutar; `Snap` `Üstte`, `Altta` veya `Dönüşümlü` olarak ayarlanır. `Üste / alta sar` ve `Transpoze`, aralığın dışındaki notaların nereye gideceğini belirler |
| Flip | `Alt+Y` | `Yatay çevir` notaları zamanda aynalar. İlk başta açık olan `Başlangıç zamanlarını koru` ile başlangıç zamanları aynalanır, notalar uzunluklarını korur. `Dikey çevir` tuşları aralıklarının ortası etrafında aynalar |
| Randomize | `Alt+R` | Velocity, pan, fine pitch, zamanlama ve uzunlukta, ayrıca Mod X, Mod Y ve release'de rastgele değişiklikler |
| Scale levels | `Alt+X` | Bir nota seviyesini seçimin başından sonuna ölçekler; `Ofset`, `Orta` (etrafında ölçeklediği değer) ve `Gerilim` ile |
| LFO | `Alt+O` | Bir nota seviyesine LFO şekli yazar. Bir `Periyot` kaydırıcısına sağ tıklayınca 1 step'ten 512 step'e kadar bir liste çıkar |

![Piano roll'un Chopper'ı: bir kesme deseni, Time mul ve yeni notalara verdiği seviyeler](/assets/img/wiki/chopper.webp)

## Akorlar

- **Akor damgası.** Araç çubuğundaki `Akor damgası` kutusu bir akor seçer. Kalemle her tıklama o zaman tüm akoru tıklanan tuşa yazar. Piano roll menüsündeki `Akor damgası: tıklanan tuş en üst notadır` akoru aşağı doğru kurar. `Shift+N` tek notalara döner.
- **Akor yardımcısı (LYNX).** Bir akor seçin ve Piano roll menüsünde `Araçlar › Akor yardımcısı...` seçeneğini seçin. Pencere akorun işaret ettiği tonu, ilgili tonları ve onların ödünç verdiği akorları, yaygından nadire doğru gösterir. Geçişi duymak için bir akorun üzerine gelin, seçimin ardına eklemek için ona tıklayın.
- **Akor şeridi (LYNX).** Playlist'in `Görünüm` menüsündeki `Chord lane (LYNX)` şarkının akorlarını izlerin üstünde gösterir. Akor eklemek için şeride çift tıklayın ya da `Notalardan akorları algıla` ve `Seçili ses klibinden akorları algıla` için sağ tıklayın. Bir ses klibinin menüsünde de `Akorları akor şeridine algıla` vardır.

## MIDI araçları ve script'ler

Piano roll menüsündeki `Araçlar › MIDI Araçları...`, Arpeggiate, Chop, Connect, Ornament, Quantize, Recombine, Span, Strum, Time Warp ve Velocity Shaper içeren bir panel açar.

`Araçlar` menüsünün `Betikler` sütunu piano roll script'lerini listeler: LYNX SHARE'in kendileri ve FL Studio kuruluysa FL Studio'nun script klasörlerindekiler dahil `.pyscript` dosyaları. `Betik klasörünü aç...` kendi script'leriniz için klasörü açar, `Son betiği yeniden çalıştır` sonuncuyu tekrarlar.

## Tuşlar

| Komut | Tuş | Ne yapar |
|---|---|---|
| Tümünü seç | `Ctrl+A` | Her notayı seçer |
| Seçimi kaldır | `Ctrl+D` veya `Esc` | Seçimi temizler |
| Kopyala, kes, yapıştır | `Ctrl+C` / `Ctrl+X` / `Ctrl+V` | Notaları kopyalar, keser veya yapıştırır |
| Çoğalt | `Ctrl+B` | Seçimi çoğaltır |
| Sil | `Del` | Seçimi siler |
| Transpoze | `Shift+Up` / `Shift+Down` | Seçimi bir yarım ton taşır |
| Oktav transpoze | `Ctrl+Up` / `Ctrl+Down` | Seçimi bir oktav taşır |
| Kaydır | `Shift+Left` / `Shift+Right` | Seçimi bir grid adımı taşır |
| Scroll | `Up` / `Down` / `Left` / `Right` | Görünümü kaydırır. LYNX ekstrası `Ok tuşları seçimi Shift olmadan taşır (LYNX)` açıkken ve Clip-launch ile Simple düzenlerinde seçimi taşırlar |
| Hızlı kuantize | `Ctrl+Q` (macOS'ta `⌥⌘Q`) | Başlangıçları ve uzunlukları kuantize eder |
| Başlangıçları kuantize et | `Shift+Q` | Yalnızca başlangıçları kuantize eder |
| Chop | `Ctrl+U` | Notaları grid'e göre doğrar |
| Glue | `Ctrl+G` | Birbirine değen notaları birleştirir |
| Legato | `Ctrl+L` | Her notayı bir sonrakine kadar sürdürür |
| Sustur, sesini aç | `Alt+M` / `Shift+Alt+M` | Seçimi susturur veya sesini açar |
| MIDI içe aktar | `Ctrl+M` | Bir MIDI dosyasını bu kanala içe aktarır |
| MIDI dışa aktar | `Ctrl+Shift+M` | Pattern'i MIDI dosyası olarak dışa aktarır |
| Zoom | `PageUp` / `PageDown` | Yakınlaştırır veya uzaklaştırır |

Nota araçları (Arpeggiate, Strum, Flip, Randomize, Quantize, Chop ve diğerleri) diyaloglar açar. Tuşları [Kısayollar](/wiki/shortcuts/) sayfasındadır.

## Bilmekte fayda var

- Piano roll tek pattern'deki tek kanalı gösterir. Geçerli pattern'i değiştirirseniz o pattern'in notalarını gösterir.
- Klavyeden piyano (`Ctrl+T`) açıkken araç harfleri hiçbir şey yapmaz.
- Sağ tık her araçla siler; tek bir nota için Eraser'a geçmeye gerek yoktur.
- Burada `S` Slide anahtarıdır. Playlist'te aynı harf Slip aracıdır.
- Düz step olmayan notalar (başka tuşlar, daha uzun notalar, slide'lar), Channel rack'te kanalın satırında step düğmeleri yerine bir minyatür göstermesine yol açar.

## İlgili sayfalar

- [Channel rack](/wiki/channel-rack/)
- [Playlist](/wiki/playlist/)
- [Kısayollar](/wiki/shortcuts/)
- [Dosya formatları](/wiki/file-formats/)
