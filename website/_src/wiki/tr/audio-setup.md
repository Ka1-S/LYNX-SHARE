---
source: 547ea287b0
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![Ayarlar penceresinin Audio sayfası, henüz bir çıkış aygıtı seçilmemiş](/assets/img/wiki/settings-audio.webp)

Ayarlar penceresinin Audio sayfası, sesin nereye gideceğini ve kayıtların nereden geleceğini seçtiğiniz yerdir. `Seçenekler › Ses ayarları...` ile açın. Kurulum sihirbazı da (`Seçenekler › Kurulum sihirbazı (dil, ses, plugin klasörleri)...`) ses çıkışını sınar.

## Ses almak

1. `Seçenekler › Ses ayarları...` yolunu açın.
2. Bir `Sürücü` seçin. Kutunun altındaki not, o sürücünün ne işe yaradığını söyler.
3. Bir `Çıkış aygıtı` seçin.
4. `Test sesi çal` düğmesine tıklayın.
5. `Durum` bölümüne bakın. Çalışan sürücüyü, örnekleme hızını ve çıkış gecikmesini gösterir; aygıt yoksa `Açık ses aygıtı yok: bir çıkış aygıtı seçin.` yazar.

## Sürücüler

`Sürücü` kutusu sisteminizdeki sürücü türlerini listeler.

| Sistem | Sürücü | Ne yapar |
|---|---|---|
| Windows | Windows Audio (shared) | Diğer programların sesi kesilmez. Windows tüm programları sabit adımlarla mikslediği için arabellek bu adımın altına inemez |
| Windows | Windows Audio (shared, low-latency period) | Yine paylaşımlıdır, ama Windows'tan daha kısa bir miks periyodu ister. Yalnızca bazı sürücüler destekler |
| Windows | Windows Audio (exclusive, lowest latency) | LYNX SHARE aygıtı tek başına kullanır. O çalarken diğer programlar sessiz kalır |
| Windows | DirectSound (legacy) | Gecikmesi yüksek, eski Windows ses yolu. Diğerleri çalışmadığında içindir |
| Windows | ASIO | Düşük gecikmeli sürücüler. Üreticinin ASIO sürücüsü kendi aygıtıyla çalışır |
| Windows | LYNX ASIO (built in) | LYNX SHARE'in kendi ASIO sürücüsü; her aygıtta, çalma ve kayıt için çalışır. `Sürücü ayarları...` paylaşımlı veya özel modu ve aygıtları seçer |
| macOS | Core Audio | Sistemin kendi sesi, diğer programlarla paylaşılır |
| Linux | PipeWire (native) | LYNX SHARE doğrudan PipeWire ile konuşur. `System default`, sistemin ses ayarlarında seçili çıkışı izler |
| Linux | JACK / PipeWire | Çalışan bir JACK sunucusu için ya da `pipewire-jack` ile PipeWire için |
| Linux | ALSA | Ses kartıyla konuşur. `default` veya `pipewire` aygıtı paylaşır, bir `hw:` aygıtı kartı yalnızca LYNX SHARE için alır |

Linux'ta ilk açılışta PipeWire, JACK ve ALSA arasından aygıtı olan ilki açılır. Kaydedilmiş seçim korunur.

`JACK / PipeWire` için çalışan bir JACK sunucusu (jackd veya jackdbus) ya da `pipewire-jack` ile PipeWire gerekir. Doğrudan ses kartına en düşük gecikme için `ALSA` ve bir `hw:` aygıtı seçin. Linux kılavuzu, [docs/LINUX.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/docs/LINUX.md), ayrıntıları verir: gerçek zamanlı öncelik kurulumu, Flatpak notu (bağımsız bir JACK istemcisi yok) ve LYNX SHARE'in PipeWire araçlarında nasıl göründüğü.

## Sayfadaki ayarlar

| Ayar | Ne yapar |
|---|---|
| `Sürücü` | Sürücü türü, yukarıdaki tablodan |
| `Çıkış aygıtı` | Master'ın çaldığı yer |
| `Giriş aygıtı` | Ses kaydı ve Mixer insert girişleri için kaynak. Varsayılan olarak `(yok)` |
| `Örnekleme hızı` | Aygıtın sunduğu hızlar |
| `Arabellek boyutu` | Aygıtın sunduğu boyutlar, her biri milisaniye cinsinden gecikmesiyle. Küçük arabellekler çalarken daha hızlı yanıt verir. Büyükleri CPU'ya daha fazla pay bırakır ve tıklama azalır |
| `Sürücü ayarları...` | Sürücünün kendi penceresini açar (ASIO sürücüleri) |
| `Test sesi çal` | Çıkış aygıtından bir test sesi çalar |
| `Giriş sesini kaydet` | Hiçbir insert kayda hazır değilken ilk iki giriş kanalını yeni bir insert'e kaydeder |
| `Dosya formatı` | Kayıtlar, aygıtın örnekleme hızında WAV 24 bit veya WAV 32 bit float olur |
| `Gidiş-dönüşü ölç` | `Ping çıkışı` çıkışından `Ping girişi` girişine bir kablo veya loopback üzerinden 8 tık çalar ve gecikmeyi ölçer; böylece kayıtlar çaldığınız yere oturur. Tıklar çok kısık dönerse (örneğin neredeyse sonuna kadar kısılmış bir kulaklık çıkışında), ardından 3 saniye boyunca hafif bir gürültü çalınır ve gecikme bundan bulunur |
| `Aygıt her açıldığında yeniden ölç` | Bağlı kalan bir loopback için: gidiş-dönüş, bir sürücü her başladığında biraz değişebilir; bu yüzden ölçüm, aygıt açıldıktan bir saniye sonra yeniden yapılır. Varsayılan olarak kapalıdır, çünkü tıkları ping çıkışında çalar |
| `İnce ayar (sample)` | Her yeni kaydı kaydırır. Pozitif değer Playlist'te daha erken demektir |
| `Metronom kanalı` | Metronomun çaldığı Mixer izi. `---` Master'dır. Tık sesi export'a asla girmez |
| `Aktarımda kesilmiş notaları çal` | Başlangıç konumunu aşan notaları çalar |
| `Aktarımda plugin'leri sıfırla` | Çalma başlarken veya atlarken efektlerin kuyruklarını temizler |

## Render ahead

`Önceden işle (küçük arabelleklerde daha az CPU)` varsayılan olarak açıktır. Audio sayfasının `CPU` bölümünde, `Smart disable` ve çoklu iş parçacığı seçenekleriyle birlikte durur. Bu bir LYNX SHARE ekstrasıdır, FL Studio'nun bir ayarı değildir.

Küçük arabellek çalmak için iyidir, ama bilgisayara her ses parçası için çok az zaman bırakır. Ağır bir proje, ortalama yükü düşük olsa bile çatırdayabilir. Render ahead yavaş parçalara daha fazla yer verir.

Açıkken, projenin kimsenin canlı çalmadığı parçaları biraz önceden, başka bir iş parçacığında render edilir ve bir bekleme kuyruğuna konur. Ses aygıtının çağırdığı kod olan audio callback'in de yalnızca canlı kısmı çalması ve hazır olanı miksleme alması yeter. Ses, onsuz olandan bit bit aynıdır. Yalnızca işin ne zaman yapıldığını değiştirir.

Bazı şeyler her zaman gerçek zamanlı kalır, böylece onları hemen duyarsınız:

- ses girişi, donanım çıkışı ya da donanım insert'i olan insert'ler ve kayıt yapan insert'ler
- çaldığınız kanallar: seçili kanallar, bir MIDI klavyeden gelen notalar, az önce çaldığınız her şey
- Master ve canlı parçaların beslediği her şey, örneğin send'ler
- metronom ve canlı metre gösteren plugin pencereleri

Geri kalanı için, çalarken yapılan bir değişiklik biraz geç duyulur: bir knob hareketi, bir fader hareketi, bir pattern'de düzenlediğiniz bir nota ya da bir plugin'in kendi penceresi. En fazla yaklaşık 25 ms. Bir knob'u çevirmeye devam ettiğiniz sürece gecikme yaklaşık bir arabelleğe iner ve durduktan çeyrek saniye sonra tekrar büyür.

Şarkıda durmak ya da atlamak, önceden render edilenleri atar. Offline export'lar render ahead'i hiç kullanmaz.

Büyük bir arabellekte bir düzenlemenin aynı anda duyulmasını istiyorsanız ya da bir şeyi düz gerçek zamanlı yola karşı sınamak istiyorsanız kapatın. Projeniz arabellek boyutunuzda zaten iyi çalışıyorsa bir fark görmezsiniz.

Render ahead'in ne zaman çalıştığını gösteren ekranda bir işaret henüz yok.

## Ses gelmiyorsa

- Önce `Durum` bölümüne bakın. Açık aygıt yoksa bir çıkış aygıtı seçin.
- Başka bir sürücü deneyin. Windows'ta `Windows Audio (paylaşımlı)` diğer programların sesini korur, `DirectSound (eski)` ise diğerleri çalışmadığında vardır.
- [Mixer](/wiki/mixer/)'daki Master fader'ını ve araç çubuğundaki `MASTER` knob'unu kontrol edin.
- Pattern modunda yalnızca geçerli pattern çalar. Boşsa hiçbir şey duymazsınız. Song modu için `L` tuşuna basın.
- Linux'ta ses bozuluyorsa `Durum`, ses iş parçacığının gerçek zamanlı öncelik alıp almadığını gösterir. Çözüm [Sorun giderme](/wiki/troubleshooting/) sayfasında.

## Ses aygıtı durursa

Bir ses arayüzü oturumun ortasında kaybolabilir: bir USB kablosu çıkar, bir sürücü yeniden başlar ya da sistem aygıtı kaldırır. LYNX SHARE bunu izler ve sizi tahminle baş başa bırakmaz.

Olanlar:

1. LYNX SHARE, aygıtın adıyla birlikte `The audio device {name} stopped` bildirimini gösterir.
2. Kayıt yapıyorsanız kayıt durur ve kayıt korunur. Bildirim bunu söyler: `Recording stopped and the take is kept.` Aygıt gitmeden önce dosyaya ulaşan her şey kayıttadır.
3. Bu arada sistem varsayılan çıkışına geçebilir. LYNX SHARE bunu sizin seçiminiz saymaz.
4. Aygıt yeniden listelendiğinde LYNX SHARE onu sahip olduğu sürücü, örnekleme hızı ve arabellek boyutuyla yeniden açar. Yaklaşık her 2 saniyede bir dener ve yaklaşık 20 saniye sonra vazgeçer. İkinci bir bildirim şunu söyler: `{name} is back: LYNX SHARE uses it again`.

İlk aygıt yokken `Seçenekler › Ses ayarları...` içinde kendiniz başka bir aygıt seçerseniz o seçim kalır. LYNX SHARE kendiliğinden geri dönmez.

Kendiliğinden yeniden açılmazsa:

- Aygıtın `Çıkış aygıtı` içinde göründüğünü kontrol edin. Yeniden seçin ve `Test sesi çal` düğmesine tıklayın.
- Kabloyu ve başka bir USB portunu deneyin, MIDI donanımı için ardından MIDI sayfasında `Aygıt listesini yenile` yapın.
- Yeniden başlatma gerektiren bir sürücüyle (örneğin bir güncellemeden sonra), sürücüyü ya da bilgisayarı yeniden başlattıktan sonra aygıtı yeniden seçin.

MIDI aygıtları aynı mantığı izler. Sonradan taktığınız bir klavye, yeniden başlatmadan `Giriş aygıtları` listesinde görünür.

LYNX SHARE bir aygıtı açarken sona ererse, örneğin sürücü takılırsa, sonraki açılış bunu beklenmedik sonlanma mesajından sonra not eder: `It stopped while the audio device {name} was opening, so LYNX SHARE started with the default device this time.` Sürücüsü çalıştığında aygıtı `Seçenekler › Ses ayarları...` içinde yeniden seçin. [Sorun giderme](/wiki/troubleshooting/) sayfasında daha fazlası var.

## Bilmekte fayda var

- ASIO yalnızca Windows'ta vardır.
- `Windows Audio (paylaşımlı)` ile en küçük arabellek, sistemin miks adımıdır. `Sürücü` kutusunun altındaki not, aygıtınız için değeri verir. Daha düşük gecikme için özel modu veya bir ASIO sürücüsü kullanın.
- PipeWire'da arabellek 32 ile 2048 sample, örnekleme hızı 44,1 ile 192 kHz arasındadır. PipeWire kendi hızını korursa LYNX SHARE'in akışını yeniden örnekler.
- PipeWire'da adı verilmiş bir aygıtın fişi çekilirse LYNX SHARE `System default` seçeneğine döner ve arabellek boyutunu korur.
- PipeWire aygıtı açar ama LYNX SHARE'den hiç ses istemezse, bir buçuk saniye sonra bir mesaj bunu söyler. Bu, akışları bağlayacak bir oturum yöneticisi (WirePlumber) çalışmadığında olur. Onu başlatın, örneğin `systemctl --user start wireplumber` ile, ya da ALSA'yı seçin.
- `Durum` ayrıca ses CPU yükünü gösterir ve kopmaları (arabellek boşalmalarını) sayar. Açık bir girişle giriş gecikmesini ve gidiş-dönüşü gösterir: bu kurulum için `Gidiş-dönüşü ölç` bir sonuç verdiyse ölçülen değeri, yoksa sürücünün değerlerini.
- Sürücüler çoğu zaman gerçekte olandan daha az gecikme bildirir. ASIO4ALL, bir USB arabirimiyle yaklaşık 4 ms'yi hesaba katmaz; `Windows Audio (paylaşımlı)` ise çok daha fazlasını atlayabilir. Ölçüm olmadan kayıtlar o kadar geç oturur. Gidiş-dönüşü her sürücü, aygıt, örnekleme hızı ve arabellek boyutu için bir kez, bir çıkıştan bir girişe kablo veya loopback ile ölçün. Loopback olmadan hiçbir şey onu ölçemez ve sürücünün değerleri kullanılır.
- ASIO4ALL aygıt seçimini her program için ayrı tutar. LYNX SHARE ASIO4ALL ile ses vermiyorsa `Sürücü ayarları...` düğmesine tıklayın ve arabiriminizi orada açın.
- Mac'te bir aygıttan kaydedip başka bir aygıttan dinlemek için (örneğin bir USB mikrofon ve dahili hoparlörler) ikisini Audio MIDI Ayarları'nda birleştirin: `+` › `Bileşik Aygıt Oluştur`, iki aygıtı da işaretleyin ve saat kaynağı olmayan aygıt için `Kayma Düzeltme`yi açın. Sonra bileşik aygıtı `Output device` ve `Input device` olarak seçin. İki ayrı aygıt kendi saatleriyle çalışır ve uzun bir kayıtta birbirinden kayar; bu da tıkırtıya yol açabilir.
- Bluetooth kulaklık ve hoparlörler, sürücünün bildirmediği kendi gecikmelerini ekler (çoğu zaman 100 ile 300 ms arası) ve birçok kulaklık, mikrofonu açıkken düşük kaliteli bir moda geçer. Kaydı ve canlı çalmayı kablolu kulaklıkla ya da ses kartınızın çıkışıyla yapın; dinlemek için Bluetooth yeterlidir.
- Sürücüleri ve aygıtları pencereyi açmadan listeleyebilirsiniz. [Komut satırı](/wiki/command-line/) sayfasındaki `--devices` bölümüne bakın.

## FL Studio'dan gelenler için: arabellek seçenekleri

FL Studio'nun ses ayarlarında dört arabellek anahtarı vardır. LYNX SHARE'de bunların hiçbiri yoktur, nedenleri şunlardır:

| FL Studio | LYNX SHARE'de |
|---|---|
| `Mix in buffer switch` (ASIO) | Her zaman açık: LYNX SHARE sürücünün arabellek geçişi içinde miksler |
| `Triple buffer` (ASIO) | `Önceden işle (küçük arabelleklerde daha az CPU)` (varsayılan olarak açık) veya daha büyük bir arabellek kullanın. İkisi de tam CPU'ya yakınken tıklamaları uzak tutar |
| `Use hardware buffer` (Primary Sound Driver) | Windows, Vista'dan beri DirectSound'u donanımda mikslemiyor |
| `Use 32-bit buffer` (Primary Sound Driver) | `Windows Audio` ve ASIO zaten 32 bit float ile çalışır. `DirectSound (eski)` 16 bit kalır |

## İlgili sayfalar

- [Ayarlar](/wiki/settings/)
- [Kayıt](/wiki/recording/)
- [MIDI kontrolcüleri](/wiki/midi-controllers/)
- [Sorun giderme](/wiki/troubleshooting/)
- [Performans ipuçları](/wiki/performance-tips/)
- [Outboard cihazlara gönderme](/wiki/hardware-outputs/)
