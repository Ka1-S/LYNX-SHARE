---
source: 98b33eb98a
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![Mixer](/assets/img/mixer.webp)

Her kanal bir Mixer insert'i (bir Mixer track'i; insert de denir) üzerinden çalar. Playlist track'leri Mixer track'i değildir: yalnızca klip tutarlar ve bir klip nerede durursa dursun kanallarının insert'leri üzerinden çalar, bu yüzden Playlist track 1, insert 1 değildir. Her insert'in bir fader'ı, pan'ı, mute ve solo düğmeleri, bir tepe ölçeri, her biri kendi dry/wet miktarına sahip en fazla 25 efekt yuvası ve dahili bir EQ'su vardır. Başka yere yönlendirmedikçe bütün insert'ler Master'da buluşur. Mixer'ı göstermek veya gizlemek için `F9` tuşuna basın.

Bir projede en fazla 500 insert olabilir. Mixer'da yeni bir tane için ekleme şeridi vardır. Mixer'ın başlık çubuğundaki kutu, `Kompakt` ile `Çok büyük` arasında sekiz şerit düzeninden birini seçer.

## Bir kanala efekt koymak

1. [Channel rack](/wiki/channel-rack/)'te kanalı seçin ve `Ctrl+L` tuşuna basın. Kanal, adını ve rengini alacağı boş bir insert'e gider.
2. Mixer'ı göstermek için `F9` tuşuna basın ve o insert'in şeridine tıklayın.
3. Efekt panelinde boş bir yuvaya tıklayın ve bir efekt seçin.
4. Efektin penceresini göstermek veya gizlemek için yuvanın adına tıklayın.
5. Karşılaştırmak için efekti bypass etmek üzere yuvanın ışığına tıklayın.

## Bir kanalı bir insert'e göndermek

Channel rack'te insert numarasını seçmek için kanalın yönlendirme kutusunu sürükleyin (veya üzerinde tekerleği kullanın). Kutuya çift tıklamak o insert'i Mixer'da gösterir.

Channel rack'teki `Ctrl+L`, seçili birçok kanal üzerinde aynı anda çalışır. Her biri kendi boş insert'ine gider.

Mixer odaktayken `Ctrl+L` (`Seçili kanalları bu mixer kanalına yönlendir`) seçili kanalları seçili insert'e gönderir; `Ctrl+Shift+L` (`Seçili kanalları bu mixer kanalından başlayarak yönlendir`) ise onları, ondan başlayarak ardışık insert'lere gönderir.

Playlist track'lerini insert'lerle eşleştirmek için Playlist menüsündeki `Playlist izlerini mixer kanallarına bağla`, geçerli proje için track 1'i insert 1'e, track 2'yi insert 2'ye bağlar ve böyle devam eder. Bir Playlist track'inin başlığının üzerine gelmek kliplerinin nerede duyulduğunu söyler (Settings › LYNX extras içinde `Yönlendirme ipuçları (LYNX)`).

## Insert'leri seçmek ve taşımak

- Seçmek için bir şeride tıklayın.
- `Ctrl`+tıklama ya da şeritler üzerinde sürükleme bir aralık seçer. `Ctrl+Shift`+tıklama birini ekler veya çıkarır.
- Seçili insert'leri taşımak için bir şeridi yana sürükleyin ya da `Alt+Left` ve `Alt+Right` tuşlarına basın.
- Insert menüsü için bir şeride sağ tıklayın. `F2` seçili insert'i yeniden adlandırır ve renklendirir.
- `Del` veya insert menüsündeki `Delete`, seçili insert'leri siler. LYNX SHARE önce sorar. Soruyu bir dahaki sefere atlamak için `Seçimimi hatırla` seçeneğini işaretleyin.

Insert'leri taşımak, araya eklemek veya silmek, send'leri, sidechain'leri ve otomasyonu kendi insert'inde tutar.

Insert menüsünün `Mixer` bölümünde ve `Seçenekler › Mixer` içinde iki komut daha vardır. `Insert'leri Playlist gibi sırala`, Playlist track'lerine bağlı insert'leri Playlist'in sırasıyla öne alır. `Silinen insert'lere giden bağlantıları gri olarak koru (LYNX)` açıkken silinen bir insert'e giden send'ler gri olarak kalır, böylece onları yeniden bağlayabilirsiniz.

## Pan yasası

Bir insert'in pan düğmesi FL Studio'nun panning yasasını izler. Proje bu seçimi `Seçenekler › Proje ayarları (tempo, ölçü işareti)...` içinde, `Pan yasası` altında tutar. Yeni projeler `Dairesel` ile başlar. FL Studio'dan içe aktarılan bir proje, kaydedildiği yasayı korur.

| Yasa | Merkez | Bir yana pan yapılmış |
|---|---|---|
| `Dairesel` | İki taraf da 0 dB | Pan yaptığınız taraf yükselir, kenarda +3 dB'ye kadar. Diğer taraf düşer ve kenarda sessizdir |
| `Üçgen` | İki taraf da 0 dB | Yüksek olan taraf 0 dB'de kalır, diğeri düz bir çizgi boyunca sessizliğe düşer |

Sağa pan yapılmış mono bir ses için bazı değerler:

| Düğme | `Dairesel` sol / sağ | `Üçgen` sol / sağ |
|---|---|---|
| Merkez | 0 dB / 0 dB | 0 dB / 0 dB |
| %50 sağ | -5.3 dB / +2.3 dB | -6.0 dB / 0 dB |
| %100 sağ | sessiz / +3.0 dB | sessiz / 0 dB |

Yasayı Mixer insert'leri ve Sampler kanalları kullanır. FL'nin seviyelerini kullanan projelerde plugin barındıran kanalların pan'ını da belirler. Bunlarda pan, FL Studio'daki gibi 1/64'lük adımlarla hareket eder.

LYNX SHARE'de yalnızca FL Studio'nun iki yasası vardır. Başka yasaların (-2.5 dB, -4.5 dB, -6 dB) bir listesi ve track başına bir pan modu henüz yoktur. Bir miks yanlarda beklediğinizden daha yüksek geliyorsa `Üçgen` deneyin.

Pan'a yeni başlayanlar için bir bakış açısı için bkz. [Mixing basics](/learn/mixing-basics/).

## Mute ve solo

Bir insert'i susturmak için mute ışığına tıklayın. Solo için sağ tıklayın veya `Ctrl`+tıklayın. `S` seçili insert'leri solo yapar, `Alt+S` onları, kendilerini besleyen insert'lerle birlikte solo yapar.

Susturulmuş bir insert'in metresi hareket etmeye devam eder. Yeni projelerde ve içe aktarılan FL Studio projelerinde efektlerini de çalıştırmayı sürdürür; yalnızca Master'a çıkışı ve send'leri kesilir. Susturulmuş bir insert'in işlem yapmasını durdurmak için insert menüsünün `Mixer` bölümünde veya `Seçenekler › Mixer` içinde `Sessize alınan insert'ler işlenmez (LYNX, CPU tasarrufu; bu proje)` seçeneğini açın. Metresi o zaman durur ve sesini açınca efektleri sıfırdan başlar.

## Efektler

Efekt paneli, seçili insert'in yuvalarını bir seferde on satır olarak gösterir; insert'te daha fazlası varsa liste kayar. Listenin altındaki `+` sekmesi her tıklamada bir yuva ekler, en fazla 25'e kadar.

- Bir yuvayı yukarı veya aşağı taşımak için sürükleyin ya da üzerinde tekerleği kullanın.
- Seçenekleri (değiştir, taşı, sil) için bir yuvaya sağ tıklayın.
- Bir yuvanın menüsündeki `Sil...` veya menü açıkken `Del`, FL Studio'daki gibi plugin'i silmeden önce sorar. `Seçimimi hatırla` işaretliyse artık sormaz; General settings içindeki `Mesajları yönet` soruyu geri getirir.
- Yuva menüsündeki `Ses efekti rafında grupla` efekti yeni bir rack'e koyar, `Tümünü ses efekti rafında grupla` bunu tüm zincir için yapar. `Grubu çöz`, tek zincirli bir rack'in efektlerini yuvalara geri koyar.
- Panelin başlığındaki anahtar, insert'in tüm efektlerini açar veya kapatır. FL Studio'daki gibi her şeridin altındaki simge satırında bulunan fiş de aynısını yapar; insert'in efekt editörlerini açmak için ona sağ tıklayın.
- Bir efekti [Browser](/wiki/browser/)'ın Plugin database bölümünden bir insert'in veya efekt yuvasının üzerine sürükleyebilirsiniz.
- Bir efekti başka bir insert'e kopyalamak için yuvanın menüsündeki `Preset'i farklı kaydet...` öğesini o insert'in şeridinin üzerine (kopya ilk boş yuvasına girer) veya efekt panelinin bir yuvasının üzerine (oradakinin yerini alır) sürükleyin. Kopya, plugin'in geçerli ayarlarını korur. Varsayılan olduğu gibi `Bir efekt yuvasını kopyalamak için başka bir inserte sürükle (LYNX)` açıkken yuvanın adını panelden bir şeridin üzerine de sürükleyebilirsiniz.
- Bütün bir insert'i kopyalamak için insert menüsünün `Dosya` alt menüsündeki `Mixer kanalı durumunu farklı kaydet...` öğesini başka bir şeridin üzerine sürükleyin. O insert aynı efektleri, seviyeyi, pan'ı, EQ'yu, adı ve rengi alır ve kendi yönlendirmesini korur.
- Insert menüsündeki `Temiz ses`, insert'e hazır bir vokal temizleme zinciri koyar.

## Bir yuvada Edison

Ses editörü ve kaydedici olan Edison, her efekt yuvasında bulunabilir; bir insert'te birkaç tane olabilir. Penceresi, bir sıra kayıt kontrolü olan ses editörüdür.

- Insert menüsündeki `Ses editörünü aç` (`Ctrl+E`), Edison'ı insert'in ilk boş yuvasına yükler ve açar. `Ses düzenleyiciyi aç ve kaydet` (`Shift+E`), şarkı çalınca kayda hazır halde yükler.
- Kayıt modları `Şimdi`, `Girişte` (varsayılan: girişin bir eşiği geçmesini bekler), `Giriş` ve `Çalarken`'dir. `Sona ekle` yeni bir kaydı oradaki sesin ardına koyar. En uzun kayıt süresi `Sınırsız` veya 1, 3, 5, 10, 30 ya da 60 dakikadır: yeni bir yuva 30 ile başlar, `Ses düzenleyiciyi aç ve kaydet` 5 ayarlar.
- `Sync`, şarkı çalarken Edison'ın sesini şarkının zamanında çalar.
- Edison, penceresini kapattığınızda da kayda devam eder.
- `Araçlar › Makrolar › Tüm Edison örneklerini kaldır`, bir soru sorduktan sonra projedeki her Edison yuvasını boşaltır.
- FL Studio projelerindeki (.flp) Edison yuvaları sesleriyle açılır.

## Insert EQ

Her insert'in kendi EQ'su vardır. Frekansını ve seviyesini ayarlamak için bir bandı sürükleyin, genişlik için tekerleği kullanın, 0 dB'ye geri koymak için bir banda çift tıklayın. Bypass etmek için EQ'nun başlığına sağ tıklayın. Dahili EQ'suz bir Mixer isterseniz yeni projeler temiz bir mixer ile başlayacak şekilde ayarlanabilir.

## Yönlendirme, send'ler ve sidechain

![Kick insert'i seçili Mixer: send'leri şeritlerin altında kablo olarak çizilmiş, sağda efekt paneli](/assets/img/wiki/mixer-sends.webp)

Yönlendirmek istediğiniz insert'i seçin. Bütün diğer şeritlerde bir yönlendirme anahtarı belirir:

- Seçili insert'i oraya göndermek için başka bir şeritteki anahtara tıklayın. Etkinleştirdikten sonra sürüklemek send seviyesini ayarlar.
- `Ctrl`+tıklama yalnızca o insert'e yönlendirir.
- `Shift`+tıklama sidechain send yapar. `Ctrl+Shift`+tıklama yalnızca sidechain yapar.
- Sağ tıklama aynı seçenekleri bir menü olarak açar.
- Pre-fader send için yönlendirme anahtarına veya send'in seviye düğmesine sağ tıklayıp `Fader öncesi send (bu kanalın fader'ı onu değiştirmez)` seçeneğini işaretleyin. Send o zaman `PRE` ile işaretlenir.

Kompresör gibi yan girişi olan efektlerin, dinlenecek insert'leri listeleyen bir `Sidechain kaynağı` seçicisi vardır. Birini seçmek yönlendirmeyi sizin için kurar.

## Gruplar ve VCA fader'ları

Mixer grupları, ok işaretleriyle katlanır (tüm gruplar için `Alt`+tıklama). Bir VCA fader'ı, üye insert'lerin kendi fader'ları kalırken seviyelerini birlikte oynatır. Bir tanesini insert menüsünden oluşturun: Group altında `VCA › Seçilenlerden yeni VCA` seçeneğini seçin.

## Headroom ve taşmalar

Mixer 32 bit kayan noktayla hesaplar; bu yüzden bir iz veya Master 0 dB'nin üzerine çıkıp sonra zarar görmeden geri inebilir. Tavan çıkıştadır: ses kartı ile 16 bit veya 24 bit WAV, FLAC, AIFF, MP3, OGG ve M4A dışa aktarmaları tam ölçeğin üzerindeki her sample'ı tam olarak tam ölçeğe keser. LYNX SHARE'in Master'da gizli bir soft clipper'ı yoktur; bu yüzden çıkışa ulaşan taşmalar sert duyulur ve olduklarında Master ölçeri kırmızıya döner. 32 bit float WAV taşmaları korur. Temiz kalmak için Master'da birkaç dB headroom bırakın: iz fader'larını indirin ya da Master'ın zincirini bir limiter ile bitirin.

## Kayıt

Her insert'in bir kayda hazırlama düğmesi vardır: şeridinin altındaki simge satırındaki nokta ve efekt panelinin giriş kutusunun yanındaki düğme. Bir insert kayda hazırken Rec ve Play, ses girişini bir Playlist klibine kaydeder. Girişi olmayan, kayda hazır bir insert, kendisine yönlendirilen sesi giriş kutusunun menüsünde seçilen konumda (varsayılan olarak `EQ'dan sonra`) kaydeder; böylece bir insert'i dinlerken bounce edebilirsiniz. `Shift+R` seçili insert'i kayda hazırlar ve kaydı tek adımda başlatır. Bkz. [Recording](/wiki/recording/).

Başka sesleri de kaydeden bir insert için harici bir giriş seçtiğinizde LYNX SHARE onu `Yalnızca harici giriş` olarak değiştirmek isteyip istemediğinizi sorar; böylece kayıtta yalnızca giriş bulunur. Insert menüsündeki `Mixer › Diske kayıt › Kayıtları ses gecikmesine göre hizala` varsayılan olarak açıktır. Kapatılırsa kaydedilen take'ler hiçbir gecikme telafisi uygulanmadan yerleştirilir.

## Tuşlar

`Ctrl+L` ve `Ctrl+Shift+L` bu anlamı yalnızca Mixer odaktayken taşır.

| Komut | Tuş | Ne yapar |
|---|---|---|
| Kanalları bağla | `Ctrl+L` | Seçili kanalları seçili insert'e bağlar |
| Ardışık insert'lere bağla | `Ctrl+Shift+L` | Seçili kanalları, seçili olandan başlayan insert'lere bağlar |
| Insert'leri taşı | `Alt+Left` / `Alt+Right` | Seçili insert'leri taşır |
| Yeniden adlandır ve renklendir | `F2` | Seçili insert'i yeniden adlandırır ve renklendirir |
| Solo | `S` | Seçili insert'leri solo yapar |
| Kaynaklarıyla solo | `Alt+S` | Seçili insert'leri ve onları besleyen insert'leri solo yapar |
| Insert'leri sil | `Del` | Seçili insert'leri, bir soru sorduktan sonra siler |
| Kayda hazırla ve kaydet | `Shift+R` | Seçili insert'i kayda hazırlar ve kaydı başlatır |
| Ses editörünü aç | `Ctrl+E` | Edison'ı insert'in ilk boş yuvasına yükler ve açar |
| Ses editörünü aç ve kaydet | `Shift+E` | Aynısı, şarkı çalınca kayda hazır |

## Bilmekte fayda var

- `Seçenekler › Mixer` içindeki `Master'ın yanında ses yüksekliği ölçer (LYNX)`, Master çıkışının kısa vadeli ve entegre loudness'ını (LUFS) ve true peak'ini bir `Sıfırla` düğmesiyle gösterir.
- `Fader ve yönlendirme otomasyonlarını da telafi et (LYNX)`, insert menüsündeki `Plugin gecikme telafisi` altında, yeni projelerde açıktır. Tüm projenin tek bir ayarıdır. Gecikme ekleyen plugin'lerle fader, pan, send ve VCA fader otomasyonunu etki ettiği ses kadar geç çalar. FL Studio yalnızca plugin düğmelerinin otomasyonunu geciktirir, bu yüzden aynı proje orada biraz farklı duyulur. FL Studio'dan gelen projelerde ve eski projelerde kapalıdır ve `FL ile aynı` onu değiştirmez.
- Birden fazla çıkışı olan bir enstrüman plugin'i her çıkışını kendi insert'inde çalabilir. Bkz. [Üçüncü taraf plugin'ler](/wiki/plugins/).
- `Ctrl+L` Channel rack'te ve Mixer'da farklı işler yapar. Rack'te boş insert'leri seçer. Mixer'da seçili insert'i kullanır.
- Yönlendirme anahtarları seçili şeritte değil, diğer şeritlerde görünür.
- Sınır, proje başına 500 insert ve insert başına en fazla 25 efekt yuvasıdır (FL Studio'da varsayılan 10'dur). `.flp` ve `.flm` dosyaları FL'nin 10 yuvasını taşır; bu yüzden bir `.flp` dışa aktarımı 10. yuvadan sonraki efektleri atlanmış olarak listeler.
- `Seçenekler › Genel ayarlar` içindeki `Yeni mixer kanallarındaki efekt slotu sayısı`, eklediğiniz insert'lerin kaç yuvayla başlayacağını (1 ile 25 arası, varsayılan 10) belirler.
- Edison'ın kaydı, proje dosyasının içinde değil, projenin klasöründe bir WAV dosyası olarak saklanır.
- Klip gridinin altındaki Session mixer yalnızca Klip başlatma iş akışına aittir. Bu Mixer'daki insert'lerin aynısını gösterir. Bkz. [Düzenler](/wiki/layouts/).

## İlgili sayfalar

- [Channel rack](/wiki/channel-rack/)
- [Recording](/wiki/recording/)
- [Otomasyon](/wiki/automation/)
- [Üçüncü taraf plugin'ler](/wiki/plugins/)
- [Enstrümanlar ve efektler](/instruments-and-effects/)
- [Loudness ölçerler](/wiki/loudness-meters/)
- [Harici cihazlara gönderme](/wiki/hardware-outputs/)
