---
source: 39fa82e8c1
---
![Solda üç sekmesi, arama kutusu, klasör ağacı ve önizleme şeridiyle Browser](/assets/img/wiki/browser-tree.webp)

Browser; sample klasörlerinizi, geçerli projenin içeriğini ve LYNX SHARE'in tanıdığı plugin'leri listeler. Göstermek veya gizlemek için `Alt+F8` tuşlarına basın. Tek başına `F8`, plugin seçiciyi açar: her enstrümanı ve efekti gösteren, ayrı bir tam ekran görünümdür.

## Projeye sample yükleme

1. Browser'ı göstermek için `Alt+F8` tuşlarına basın.
2. `TÜMÜ` sekmesinde bir klasörü açmak için üzerine tıklayın.
3. Dinlemek için bir ses dosyasına tıklayın. `Up` ve `Down` dosyalar arasında gezinir ve her birini önizler.
4. Sample'ı içeren yeni bir kanal oluşturmak için dosyayı [Channel Rack](/wiki/channel-rack/)'e sürükleyin ya da dosyaya sağ tıklayıp `Yeni kanalda aç` seçeneğini seçin.
5. Ya da ses klibi oluşturmak için dosyayı [Playlist](/wiki/playlist/)'e sürükleyin.

## Sekmeler

| Sekme | Gösterdiği |
|---|---|
| TÜMÜ | Geçerli proje, Plugin veritabanı ve tüm sample klasörleri |
| PROJE | Yalnızca geçerli projenin kullandıkları: pattern'ler, efektler, generator'lar, otomasyon, ses dosyaları |
| YILDIZLI | Yıldızladığınız dosyalar ve klasörler (sağ tık, sonra `Yıldızlı`) |

## Gezinme ve önizleme

- Bir klasörü açmak veya kapatmak için üzerine tıklayın. Menü için sağ tıklayın (tümünü daralt, dosya yöneticisinde göster).
- Dinlemek için bir ses dosyasına tıklayın. Listenin altındaki önizleme şeridi dosyanın dalga formunu gösterir. Dosyayı yeniden dinlemek için şeride tıklayın ya da dosyaymış gibi şeritten sürükleyin.
- Önizleme şeridinin üstündeki panel, seçili dosyanın tarihini, boyutunu ve yolunu gösterir.
- LYNX SHARE'in yükleyebildiği her ses dosyası listelenir: WAV, AIFF, FLAC, OGG, Opus, WebM / Matroska ses, MP3, WavPack, M4A ve AAC. `Ses` filtresi ve Dosya türleri menüsü aynı listeyi kullanır.

## Sample kullanma

| Eylem | Ne yapar |
|---|---|
| Çift tık | FL Studio'daki gibi dosyayı yeniden önizler. LYNX ekstrası `Browser'da bir sample'a çift tıklayınca yeni bir kanala ekle (LYNX)` açıkken ve Klip başlatma yerleşiminde her zaman sample'lı yeni bir kanal ekler |
| Sağ tık › `Yeni kanalda aç` | Sample'lı yeni kanal |
| Channel Rack'e sürükleme | Yeni kanal ya da bir satırın üstüne bırakırsanız sample o satıra yüklenir |
| Playlist'e sürükleme | Ses klibi |
| `Enter` | Dosyayı seçili kanala yükler |
| `Shift+Up` / `Shift+Down` | Önceki veya sonraki dosyaya geçer ve seçili kanala yükler |

Sonuncusu, pattern çalarken farklı sample'ları yerinde denemenizi sağlar.

Bir sample'ın sağ tık menüsünde ayrıca `Playlist'e ses klibi olarak gönder`, `Yeni Sampler kanalında aç`, `Yeni Fruity Granulizer kanalında aç`, `Yeni Fruity Slicer kanalında aç`, `Yeni Slicex kanalında aç` ve `Analyse sample...` (aşağıda) bulunur.

## Diğer dosya türleri

- **Proje**: çift tık açar.
- **MIDI dosyası**: çift tık, onu proje olarak açar.
- **SoundFont veya SFZ**: tıklamak önizler, çift tık bir LYNX Soundfont kanalı oluşturur (ya da seçili kanala yükler). Bir `.sf2` veya `.sf3` için sağ tık › `DirectWave'de aç` preset'i yeni bir DirectWave kanalı olarak açar, `Seçili DirectWave'e gönder` ise onu seçili DirectWave kanalına yükler.
- **DirectWave, GigaStudio veya Kontakt enstrümanı** (`.dwp`, `.dwb`, `.gig`, korumasız `.nki`): çift tık ya da sağ tık › `Yeni kanalda aç` onunla bir DirectWave kanalı oluşturur, `Seçili kanala gönder` ise onu seçili DirectWave kanalına yükler. Birden fazla enstrüman içeren bir `.gig` hangisinin kullanılacağını sorar. Korumalı Kontakt kütüphaneleri reddedilir.
- **Mixer preset'i**: çift tık, seçili Mixer insert'lerine yükler; ya da bir insert'in üstüne sürükleyin.
- **Efekt preset'i**: bir Mixer insert'inin üstüne sürükleyin.

## Plugin veritabanı

Plugin veritabanı girdisi, LYNX SHARE'in dahili enstrümanlarını ve efektlerini ve kurulu plugin'leri listeler. `Shift+F8` doğrudan oraya götürür.

- Bir enstrümana çift tıklayın, yeni kanal olarak eklenir; ya da Channel Rack'e sürükleyin.
- Bir efekte çift tıklayın, seçili [Mixer](/wiki/mixer/) insert'ine eklenir; ya da bir insert'in veya efekt yuvasının üstüne sürükleyin.
- Bir plugin'i yeniden adlandırmak için ona sağ tıklayıp `Yeniden adlandır...` seçeneğini seçin. Bunun varsayılan bir tuşu yoktur: `F2`, FL Studio'da önceki arama eşleşmesinin tuşudur.
- Plugin'leri klasörlere ayırmak için bir plugin'e sağ tıklayıp `Klasöre taşı` seçeneğini seçin. Mixer'in yuva menüsü ve Channel Rack'in ekleme menüsü de her üst klasörü listeler.

## Sample'ı analiz etme

![Sample analizi paneli: bir loop'un temposu, tonu, ölçü cinsinden uzunluğu ve ses yüksekliği, bunları projede kullanma düğmeleriyle](/assets/img/wiki/analyse-sample.webp)

`Araçlar › Analyse sample...` bir ses dosyasını okuyan ve projede nasıl kullanacağınızı söyleyen bir panel açar. Panel ayrıca Browser'daki bir sample'ın sağ tık menüsünden, Playlist'teki bir ses klibinin menüsünden, bir Channel rack kanalının menüsünden ve son indirilen bir dosyanın `Analiz et` düğmesinden açılır. Panele bir dosya veya bağlantı bırakın ya da `Dosya aç...` düğmesine tıklayın.

| Satır | Ne gösterir |
|---|---|
| `Tempo` | BPM cinsinden tempo ve okumanın ne kadar güvenilir olduğu; dosyanın tempo verisinden, adından veya sesinden. ÷2 ve ×2 yarı veya çift hızdaki bir okumayı düzeltir |
| `Ton` | Camelot kodu ve ilişkili tonuyla ton; ayrıca NewTone veya Auto-Tune'da ayarlanacak ton ve gam |
| `Uzunluk` | Projenin temposunda ve dosyanın kendi temposunda ölçü cinsinden uzunluk |
| `Loudness` | Entegre ses yüksekliği (LUFS) ve true peak |

- `Projede kullan` projenin temposunu ve tonunu sample'ınkine ayarlar (işaretli olanlar; her biri için bir geri alma adımı).
- `Proje temposuna uydur` klibi kendi perdesinde proje temposuna warp eder (Auto-warp). Bir dosya önce Playlist'e eklenir.
- Dalga formunu Playlist'e veya Channel rack'e sürükleyin ya da `Playlist'e gönder`, `Ses editöründe düzenle...`, `Notlar...` (Convert to MIDI) ve bir Playlist klibi için `Stem'ler...` seçeneklerini kullanın.

Analiz arka planda çalışır ve her dosya için hatırlanır; bu yüzden dosyayı yeniden açmak değerleri hemen gösterir.

## Son indirilenler

Plugin veritabanından sonra gelen `Son indirilenler` girdisi, İndirilenler klasörünüze son 30 günde gelen ses dosyalarını, en yenisi başta olacak şekilde, ve `Bağlantıdan ses indir...` ile kaydedilen dosyaları listeler. Bitmemiş indirmeler hariç tutulur. Bir dosyanın üzerine gelip `Analiz et` düğmesine tıklayarak onu analiz panelinde açın.

Klasör yalnızca girdiyi ilk kez açtıktan sonra, sistemin değişiklik bildirimleriyle izlenir. Yeni bir ses dosyası geldiğinde bir bildirim onu analiz etmeyi önerir. Girdiye sağ tıklayınca `İndirilenler klasörünü aç`, `LYNX'in Downloaded klasörünü aç`, `Bağlantıdan ses indir...` ve `Hide Recent downloads (Settings › LYNX extras)` seçenekleri çıkar. Anahtar, LYNX ekstralarındaki `Browser'da son indirilenler (LYNX)` ayarıdır ve varsayılan olarak açıktır.

## Bağlantıdan ses indirme

`Araçlar › Bağlantıdan ses indir...`, analiz panelinin `Bağlantıdan indir` alanı veya panele bırakılan bir bağlantı, web'den bir dosyayı `Documents/LYNX/Downloaded` içine kaydeder, Son indirilenler altında listeler ve analiz eder.

- Ses dosyalarına doğrudan bağlantıları (`.wav`, `.mp3`, `.flac`, `.ogg`, `.m4a` ve diğer ses türleri) ve Internet Archive öğelerini kabul eder; öğenin ilk özgün ses dosyasını seçer.
- Başka her şey reddedilir: onu tarayıcınızla indirin, LYNX SHARE de Son indirilenler altında listeler.
- Ses olmadığı anlaşılan bir dosya silinir. Çevrimdışı modda hiçbir şey alınmaz ve hiçbir şeyin üzerine yazılmaz.

Yalnızca haklarına sahip olduğunuz sesi alın ve kullanın: bundan ve sitenin koşullarına uymaktan siz sorumlusunuz.

## PROJE sekmesi

Burada listelenen pattern'lere tıklayarak onları geçerli pattern yapabilir, çift tıklayarak [Piano Roll](/wiki/piano-roll/)'da açabilir ya da Playlist'e sürükleyebilirsiniz. Geçerli proje bölümü ayrıca geri alma geçmişini de listeler: bir adıma geri dönmek için ona tıklayın.

## Arama

İmleci arama kutusuna getirmek için `Ctrl+F` tuşlarına basın. Seçili klasörde (ya da tüm klasörlerde) ve altında arar. PROJE sekmesinde projenin öğelerinde arar.

Tüm kelimeler eşleşmelidir. Kutu ayrıca `OR`, bir kelimeyi dışlayan eksi işareti ve `*` joker karakterlerini de kabul eder:

```
kick -loop
snare OR clap
hat*.wav
```

Klasörler arka planda dizinlenir. Browser menüsündeki `Arama dizinini yenile` dizini yeniden oluşturur.

## Kendi klasörleriniz

Sample, proje veya SoundFont klasörü eklemek için Browser'ın klasör listesindeki `Klasör ekle` seçeneğini kullanın. Arama klasörleri `Seçenekler › Dosya ayarları (arama klasörleri)` altındadır.

## Tuşlar

Ok tuşları, `Enter`, `F2` ve `F3` için Browser'ın odakta olması gerekir.

| Komut | Tuş | Ne yapar |
|---|---|---|
| Browser'ı göster | `Alt+F8` | Browser'ı gösterir veya gizler |
| Plugin seçici | `F8` | Tam ekran plugin seçiciyi açar |
| Plugin veritabanı | `Shift+F8` | Plugin veritabanı girdisine atlar |
| Arama | `Ctrl+F` | İmleci arama kutusuna getirir |
| Gezin ve önizle | `Up` / `Down` | Önceki veya sonraki dosyayı seçer ve çalar |
| Klasörü kapat | `Left` | Klasörü kapatır ya da üst klasörüne geçer |
| Klasörü aç | `Right` | Klasörü açar |
| Yükle | `Enter` | Dosyayı seçili kanala yükler |
| Geç ve yükle | `Shift+Up` / `Shift+Down` | Önceki veya sonraki dosyaya geçer ve seçili kanala yükler |
| Önceki arama eşleşmesi | `F2` / `Shift+F3` | Aramayla eşleşen önceki öğeyi seçer |
| Sonraki arama eşleşmesi | `F3` | Aramayla eşleşen sonraki öğeyi seçer |
| Yapıyı daralt | `Ctrl+Up` | Bütün klasörleri kapatır |

## Bilmekte fayda var

- Bir klasörü listeden kaldırmak onu diskten silmez.
- `F8` ile `Alt+F8` farklı şeylerdir. `F8` plugin seçici, `Alt+F8` Browser'dır.
- Arama sonuçları arka planda oluşturulan bir dizinden gelir. Browser menüsündeki `Arama dizinini yenile` onu yeniden oluşturur.
- `Enter` dosyayı seçili kanala yükler. Bir sample'a çift tık yalnızca onu önizler; LYNX ekstrası `Browser'da bir sample'a çift tıklayınca yeni bir kanala ekle (LYNX)` açıksa yeni kanal ekler (Klip başlatma yerleşimi her zaman ekler).

## İlgili sayfalar

- [Channel Rack](/wiki/channel-rack/)
- [Üçüncü taraf plugin'ler](/wiki/plugins/)
- [Dosya formatları](/wiki/file-formats/)
- [Geri alma ve geçmiş](/wiki/undo-history/)
- [Enstrümanlar ve efektler](/instruments-and-effects/)
