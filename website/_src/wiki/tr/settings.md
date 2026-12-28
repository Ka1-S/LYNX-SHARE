---
source: d48e28015d
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![Settings penceresinin General sayfası, üstte sayfa sekmeleri](/assets/img/wiki/settings-general.webp)

Ayarlar penceresinin dokuz sayfası vardır: FL Studio sırasıyla MIDI, Audio, General, Files, Theme, Project ve Info, ardından LYNX SHARE'in kendi sayfaları Ableton Link ve LYNX extras. Downloader içeren sürümde ayrıca Downloader sayfası vardır. Project ve Info açık projeye aittir ve onunla birlikte kaydedilir; diğer sayfalar programa aittir. Her sayfanın `Seçenekler` menüsünün en üstünde kendi girişi vardır.

## Bir ayarı değiştirmek

1. `Seçenekler` menüsünü açın ve bir sayfa seçin, örneğin `Genel ayarlar...`.
2. Başka bir sayfaya geçmek için üstteki başka bir sekmeye tıklayın.
3. Ayarı değiştirin. Dil ve arayüz yazı tipi dışında hemen uygulanır; bu ikisi LYNX SHARE yeniden başlatıldığında uygulanır.
4. Bir sayfayı baştan başlatmak için pencerenin altındaki `Bu sayfayı sıfırla` düğmesine tıklayın ve onaylayın. `Geri al` onu birkaç saniye boyunca geri getirir. Kurulumu size ait kılan şeyler kalır: dil ve düzen stili, ses ve MIDI cihazları, kontrolcü bağlantıları ve kayıtlı tema presetleriniz. Project, Info ve Files sayfalarında sıfırlama yoktur.

`F10` MIDI sayfasını, `F11` Info sayfasını açar.

## Audio

`Seçenekler › Ses ayarları...`. Sürücü, aygıtlar, örnekleme hızı, arabellek boyutu ve kayıt. Bu sayfayı [Ses ayarı](/wiki/audio-setup/) anlatır. `Kayıt` altında `Dosya formatı` artık `WAV 16 bit (cihazın örnekleme hızı)` seçeneğini de sunar.

## MIDI

![MIDI sayfası: giriş aygıtları, master sync'li çıkış aygıtları ve harici sync](/assets/img/wiki/settings-midi.webp)

`Seçenekler › MIDI ayarları...`

| Ayar | Ne yapar |
|---|---|
| Giriş aygıtları | Her aygıt kapatılabilir, yalnızca tek bir MIDI kanalını dinleyebilir ve seçili kanallar yerine Channel rack'in sabit bir kanalını çalabilir |
| `Kontrolcü türü` | Her giriş aygıtı için: `Otomatik algıla`, `Genel denetleyici` veya Mackie Control gibi bir kontrolcü profili. Yanındaki satır ışıkları ve ekranı alan portu belirtir |
| `MPE denetleyici` | Bir aygıtın MIDI kanal listesinin sonunda. Her nota kendi bend'i, timbre'ı ve basıncıyla gelir. İkinci bir kutu üye kanalları ayarlar |
| `Aygıt listesini yenile` | Aygıtları yeniden arar ve kontrolcü profillerinizi yeniden okur |
| `Denetleyici profilleri klasörü` | Kendi kontrolcü profilleriniz (`*.lynxctl`) için klasörü açar |
| `Master senkron gönder` | Bir çıkış aygıtına Song Position Pointer'lı MIDI clock ya da MIDI Time Code gönderir. `Ofset (ms)` onu daha geç veya daha erken gönderir |
| `All notes off gönder` | Başlatmada ve dışa aktarmadan sonra aygıta all notes off gönderir |
| `Harici clock senkronu` | LYNX SHARE seçilen girişin MIDI clock'unu izler: tempo, start, continue, stop ve konum |
| `Velocity` | MIDI aygıtlarından gelen notalar için: çalındığı gibi, yumuşak, sert veya sabit |
| `Performans modu kanalı` | Bu kanaldaki notalar Performance modunda Playlist kliplerini başlatır |
| `Song işaretçisine atlama` | Bu kanaldaki notalar çalmak yerine şarkıyı bir işaretçiye götürür |
| `Pickup (devralma modu)` | Kontrolcü, bir parametreyi ancak şu anki değerine ulaştıktan sonra oynatır |
| `Ayak pedalı nota bırakmayı yönetir` | Varsayılan olarak açık: sustain ve sostenuto pedalları notaları tutar. Kapalıyken pedal plugin'lere gider |
| `Oyun kumandası kullan` | Bir oyun kumandası transport'u çalıştırır ve bir MIDI kontrolcüsü gibi bağlanabilir. Varsayılan olarak kapalı |
| Bağlantılar | Bu projenin kontrolcü bağlantıları, sonra genel olanlar; `Bağlantıyı kaldır` ve `Tümünü kaldır` ile |

## General

`Seçenekler › Genel ayarlar...`

| Ayar | Ne yapar |
|---|---|
| `Yerleşim stili` | Pattern iş akışı (varsayılan), Klip başlatma iş akışı veya Basit iş akışı |
| `Varsayılan şablon`, `Başlangıç projesi` | `Dosya › Yeni` ile açılan şablon ve başlangıçta açılan şey: `Boş proje`, `Varsayılan şablon` veya `Son kullanılan proje`. `Dosya › Şablon olarak kaydet...` kendi şablonlarınızı ekler |
| `Live setlerinin oturum klipleri` | İçe aktarılan bir Live setinin session kliplerinin gideceği yer: klip gridi veya aranjmandan sonra Playlist |
| `Dil`, `Arayüz yazı tipi` | Bir sonraki açılışta uygulanır. Yazı tipi listesi her yazı tipini kendi harfleriyle gösterir |
| `Arayüz boyutu`, `Menü aralığı` | Tüm arayüzün ölçeği ve kompakt ya da rahat menüler |
| `Dalga formları` | Temiz (klibin rengi) ya da spektral renkler; isteğe bağlı olarak stereo kanallar ayrı |
| `Nota adları`, `Siyah tuşlar` | İngilizce, Germen veya solfej adları; diyez veya bemolle |
| `Plugin stili` | Dahili plugin pencerelerinin görünümü: otomatik ya da her plugin için tek bir stil |
| `Animasyonlar`, `Animasyon hızı` | Arayüz animasyonları ve çalma imlecinin ile ölçerlerin ne sıklıkla hareket ettiği |
| `LYNX SHARE arka plandayken daha yavaş animasyon` | Windows ve macOS: Odak başka bir programdayken çalma imleci ve ölçerler saniyede en fazla 30 kez hareket eder (varsayılan olarak açık; CPU tasarrufu sağlar) |
| `GPU ile çiz (Direct2D)` | Grafik sürücüsü çöküyorsa ya da ekran titriyorsa kapatın |
| Startup | Açılış ekranı, açılış sesi ve her açılışta arka planda yeni plugin aramak |
| Editing | Klavyeden piyano, kanal editörlerini açık tutmak, arama süresini hatırlamak, esnetilmiş pattern kliplerini döngüye almak |
| `Tüm yeni plugin'leri ayır` | Açık: eklediğiniz bir plugin'in penceresi panellerin üstünde ayrı açılır. Kapalı (varsayılan): ana pencerede yerleşik açılır |
| `Piano roll'da monofonik boyama` | Açık: Paint aracı her yeni notanın altındaki notaların yerini alır, Shift ise üzerlerine boyar. Kapalı: tersi |
| `Bağlı modülleri otomatik seç` | Bir plugin penceresine odaklanmak onun mixer track'ini seçer. Varsayılan olarak açık |
| `Yazma klavyesi önceliğini varsayılan olarak kapat` | Bundan sonra eklediğiniz plugin'ler için. Varsayılan olarak kapalı |
| `Maksimum geri alma seviyesi` | 25 ile 1000 arası |
| `Mesajları yönet` | `İpuçları ve uyarılar` altında. İşaretli iletiler gösterilir. Sorusunu atlamak için birinin işaretini kaldırın |
| Backup | Yedek kopyanın ne sıklıkla kaydedildiği, proje başına kaç tanesinin tutulduğu ve `Yedek klasörünü aç`. `Yeni bir proje kaydedilirken ad ve konum sor (FL'nin Farklı kaydet penceresi)`, `Bunu bir daha gösterme` sonrasında Save as penceresini yeniden açar |
| `Plugin'leri ayrı süreçte çalıştır` | Çöken bir plugin LYNX SHARE'i de çökertmez. Varsayılan olarak kapalı |
| `Eksik plugin'lerin yerine LYNX SHARE karşılıklarını kullan` | Varsayılan olarak açık. Bir proje kurulu olmayan bir üçüncü taraf plugin'i kullandığında, LYNX SHARE'in karşılığı varsa eşleşen ayarlarla yüklenir. Proje özgün plugin'i korur ve kurulduğunda yeniden kullanır |
| `Açık plugin düzenleyicisi sayısını sınırla` | En fazla 25 plugin editör penceresi açık kalır. Varsayılan olarak açık |
| `Çökme raporları` | Bir çökme veya donmadan sonra sor (varsayılan), her zaman gönder ya da hiç gönderme |
| `Güncellemeleri otomatik denetle` | Açılışta güncelleme denetimi, `Şimdi denetle` ile birlikte. Son otomatik denetim başarısız olduysa, altındaki bir satır ne zaman ve neden olduğunu söyler |
| `Çevrimdışı mod (hiçbir ağ bağlantısı yok)` | Açtığınız andan itibaren ve her açılışta güncelleme denetimi, çökme raporu yüklemesi, model indirmesi veya canlı oturum yoktur. Pencere başlığında `(çevrimdışı)` yazar ve web bağlantıları tarayıcınızı açmak yerine kopyalanır. `LYNX_OFFLINE=1` veya `--offline` onu bir çalıştırma için açar |

## Theme

`Seçenekler › Tema (renkler, arka plan)...`

| Ayar | Ne yapar |
|---|---|
| Tema kutusu | Bir preset seçer. `İçe aktar...` ve `Dışa aktar...` `.lynxtheme` dosyalarını okur ve yazar, `Preset kaydet...` geçerli temayı saklar, `Varsayılan tema` varsayılan temayı geri getirir |
| `Vurgu rengi`, `Arka plan`, `Çalışma alanı` | Bir temanın üç rengi. Çalışma alanı rengi arka planı kendiliğinden izleyebilir |
| Çalışma alanı görüntüsü | Pencerelerin arkasında bir PNG, JPEG veya GIF; `Görüntü sığdırma`, `Görüntü opaklığı` ve `Görüntüyü karart` ile |
| Açılış sesi | 30 saniye veya daha kısa kendi sesiniz ya da LYNX SHARE'in kendi sesi (`Varsayılan ses`) |

## Files

`Seçenekler › Dosya ayarları (arama klasörleri)...`

| Ayar | Ne yapar |
|---|---|
| Eksik sample'lar için arama klasörleri | Missing files penceresi bu klasörlerde ve alt klasörlerinde kendiliğinden arar |
| Browser klasörleri | Browser'ın klasör listesinde gösterilir ve eksik sample'lar için de aranır |
| Plugin klasörleri | `Seçenekler › Plugin tara` ile plugin için taranır |

## LYNX extras

`Seçenekler › LYNX ekstraları...`. LYNX SHARE'in kendi eklemeleri tek bir yerde. Yalnızca görünümü değiştirenlerin bazıları varsayılan olarak açıktır, birkaç küçük ekleme de öyle: Playlist'e bırakılan MIDI dosyaları pattern klibi olur, klibin kazanç tutamacı görünür kalır, Klip başlatma iş akışındaki yeni projelerde her track için bir mixer track'i olur, plugin listelerinde Recent listesi ve plugin başına tek satır, Browser'da MIDI önizlemesi, Tab ile tamamlama ve Recent downloads, ayrıca Klip başlatma iş akışında bırakılan sesin tempoyu izlemesi. Açık olanlardan ikisi sesi değiştirir: esnetilmiş pattern klipleri pattern'lerini tekrarlar ve Basit iş akışında bırakılan bir loop, sesinde bulunan tempoyu ve tonu alır. Diğerleri kapalıdır. **FL-exact**, FL Studio'nun da yaptığı iki ekstra dışında tüm ekstraları kapatır: Esc ile odaktaki pencerenin kapanması ve başlangıç sayfası. **Recommended** her birini varsayılanına döndürür. Her anahtar, satırının adını verdiği menüdeki veya sayfadaki ayarın aynısıdır ve varsayılan olarak açık olan her birinin satırı bunu söyler.

| Ayar | Ne yapar |
|---|---|
| `Master'ın yanında ses yüksekliği ölçer (LYNX)` | Master'ın kısa vadeli ve entegre loudness'ı (LUFS) ve true peak'i, bir Reset düğmesiyle |
| `Yalnızca kullanılan insert'leri göster` | Hiçbir şeyin kullanmadığı Mixer insert'lerini gizler |
| `Silinen insert'lere giden bağlantıları gri olarak koru (LYNX)` | Bir insert'i silmek ona giden bağlantıları korur, böylece yeniden bağlanabilirler |
| `Mixer grupları Playlist'i izler (LYNX)` | Mixer'ın grupları Playlist'in track gruplarını yansıtır |
| `Otomasyon şeritleri` | Otomasyon bir Playlist track'inin altında şeritlerde durabilir |
| `Cetvel: şarkı ölçüleri (LYNX)` | Piano roll'un cetveli, pattern'in şarkıda çaldığı yerin ölçü numaralarını gösterir |
| `Bir kontrolün üzerine gelince değerini farenin yanında göster (LYNX)` | Değer yalnızca ipucu çubuğunda değil, imlecin yanında da görünür |
| `Döngü kaydından sonra yalnızca son geçiş çalar` | Önceki geçişler altında, sessize alınmış olarak kalır |
| `W, seçili cihazın penceresini gösterir veya gizler` | Device view için bir tuş |
| `Bir cihazı seçmek, Mixer'da insertini seçer` | Mixer, Device view'da seçilen aygıtı izler |
| `Oyun kumandası kullan` | MIDI sayfasındakiyle aynı anahtar |
| `İz başlığını sürüklemek izi taşır (LYNX)` | Açık. Bir Playlist track başlığında düz bir sürükleme track'i taşır. Kapalıyken bunu FL Studio'daki gibi yalnızca `Alt`+sürükleme yapar |
| `Ctrl+V pastes files copied in the file manager (LYNX)` | Açık. Dosya yöneticinizde kopyalanan ses veya MIDI dosyaları, bir bırakmanın yerleştireceği gibi yapıştırılır: Playlist'e, Channel rack'e veya Browser'a |
| `Bir efekt yuvasını kopyalamak için başka bir inserte sürükle (LYNX)` | Açık. Efekt panelinden bir şeridin üzerine sürüklenen yuva adı, efekti ayarlarıyla birlikte kopyalar |
| `Farklı kaydet ve Yeni proje klasörüne kaydet, Farklı kaydet penceresini kullanır (LYNX)` | Kapalı. Kaydedilmiş bir projenin Save as işlemi dosya penceresi yerine Save as penceresini kullanır |
| `Shift+drag a selected channel's volume or pan knob: every selected channel follows (LYNX)` | Açık. Channel rack'te birkaç kanal seçiliyken knob her birinde hareket eder |
| `Seçili bir kanalın düğmeleri ve sessiz anahtarları seçili tüm kanalları değiştirir (LYNX)` | Kapalı. Aynısı `Shift` olmadan; Ableton Live'ın mixer'ındaki gibi sıfırlama ve mute anahtarı için de geçerlidir |
| `Browser'da son indirilenler (LYNX)` | Açık. Browser, Downloads klasörünüze gelen ses dosyalarını her biri bir `Analiz et` düğmesiyle listeler ve bir bildirim yeni bir dosyayı analiz etmeyi önerir. Bkz. [Browser](/wiki/browser/#recent-downloads) |
| `Klip başlatma iş akışında bırakılan ses tempoyu izler` | Açık. Klip başlatma iş akışına bırakılan ses, bırakmayla aynı geri alma adımında projenin temposuna warp edilir (Auto-warp) |
| `Playlist'e bırakılan ses tempoyu izler (Pattern iş akışı, LYNX)` | Kapalı. Aynısı, FL Studio'nun bırakılan klibi olduğu gibi bıraktığı Pattern iş akışında |

## Project

![Project sayfası: zaman ayarları, groove ve akort, timebase ve Playlist seçenekleri](/assets/img/wiki/settings-project.webp)

`Seçenekler › Proje ayarları (tempo, ölçü işareti)...`

| Ayar | Ne yapar |
|---|---|
| `Zaman ayarları` | Zaman bölümü (ölçü başına vuruş, vuruş başına step) ya da geleneksel bir ölçü işareti (pay ve payda) |
| `Tempo`, `Ölçü başına vuruş` | Projenin tempo değeri ve bir ölçüdeki vuruş sayısı |
| `Swing`, `Master pitch` | Genel swing miktarı ve sent cinsinden master pitch |
| `Otomatik çapraz geçişler` | Bir track'te üst üste binen ses klipleri, çakışma boyunca crossfade yapar |
| `Varsayılan fade`, `Varsayılan crossfade` | `Klip fade'leri ve crossfade'leri` altında: LYNX SHARE'in eklediği fade'lerin (5 ms, S eğrisi veya düz) ve crossfade'lerinin (10 ms, S eğrisi veya eşit güç) uzunluğu ve şekli. Bunlar projenin değil, sizin ayarlarınızdır |
| `İçe aktarılan ve bırakılan ses klipleri fade in ve fade out alır (LYNX)`, `Kaydedilen ses klipleri fade in ve fade out alır (LYNX)`, `Bir kesim, iki parçaya da kesim noktasında bir fade verir (LYNX)` | Varsayılan olarak kapalı, çünkü FL Studio'da bunların hiçbiri yoktur. LYNX extras içinde de bulunurlar |
| `Kesimde crossfade` | Crossfade yok ya da kesimin solunda, sağında veya ortasında bir crossfade |
| `FL'nin (fade yok)` | Her anahtarı kapatır ve uzunlukları ve şekilleri geri getirir |
| `Comp geçişi` | Take'lerden comp oluştururken kullanılan crossfade uzunluğu, milisaniye cinsinden |
| `Kliplerde kesilmiş notaları çal` | Bir pattern klibinden önce başlayan nota, klibin başından itibaren çalar |
| `Kesme grupları için hızlı tık giderme` | Cut grupları notaları keserken daha hızlı rampa |
| `Pan yasası` | Circular (merkez 0 dB, pan yapılan yanda +3 dB) ya da Triangular (yüksek yan seviyesini korur). Mixer insert'leri ve Sampler kanalları için |

## Customize

`Özelleştir` penceresi bir Ayarlar sayfası değildir. Araç çubuğuna sağ tıklayıp `Araç çubuğunu özelleştir...` seçeneğini ya da bir Playlist track başlığına sağ tıklayıp `İz başlığı öğeleri...` seçeneğini seçin.

| Sekme | Ne yapar |
|---|---|
| `Araç çubuğu` | Hangi araç çubuğu panellerinin gösterileceği, sıraları ve genişlikleri, ve kendi araç çubuğu presetleriniz |
| `Sabitlenen eylemler` | Komut paletinden araç çubuğuna sabitlediğiniz komutlar |
| `İz başlığı` | Bağlı Playlist track başlıklarının gösterdiği kontroller ve ses seviyesinin fader mı knob mu olacağı |
| `Menüler` | Bir ana menü veya sağ tık menüsü seçin, ardından öğelerini gizleyin, taşıyın veya renklendirin ve ayırıcılar ekleyin. `Bu menüyü sıfırla` ve `Tüm menüleri sıfırla` geri döndürür. Gizlenen bir öğe komut paletinden ve kısayolundan çalışmaya devam eder |

## Info

`Seçenekler › Proje bilgisi...`. Projenin başlığı, yazarı, türü, web bağlantısı ve yorumları ile `Proje açıldığında bu sayfayı göster`. Alt kısımda projenin ne zaman oluşturulduğu ve çalışma süresi görünür.

## LYNX önbellekleri nerede tutar

LYNX SHARE, bir sonraki çalma veya açma daha hızlı olsun diye bazı işleri diskte tutar. Bu dosyalar istediğiniz zaman silinebilir. Gerektiğinde yeniden oluşturulurlar ve aşağıda belirtilen bir durum dışında hiçbir proje onlara bağlı değildir.

| Ne | Nerede | Boyut |
|---|---|---|
| Sample'ların esnetilmiş kopyaları (tempo veya pitch değiştirdiğinizde oluşur) | Sistemin geçici klasöründe `LYNX-cache` adlı bir klasör | 1 GB'ı aşınca, en eskiden başlayarak 1 GB'ın 3/4'üne kadar kırpılır |
| Hızlı çalma için WAV olmayan sample'ların çözülmüş kopyaları | Aynı `LYNX-cache` klasörü | 2 GB'ı aşınca, en eskiden başlayarak 2 GB'ın 3/4'üne kadar kırpılır |
| Dalga formu görüntüleri (`wavecache`) | LYNX SHARE'in önbellek klasörü (aşağıda) | En fazla 600 dosya; en eskiler önce gider |
| Plugin listesi için plugin görüntüleri (`plugin-thumbs`) | LYNX SHARE'in önbellek klasörü | Küçük |
| Bir videodan alınan ses, WAV'a çözülmüş M4A / AAC ve ADR bip'leri (`video-audio`, `adr`) | LYNX SHARE'in önbellek klasörü | Sınır yok |

LYNX SHARE'in önbellek klasörü Linux'ta `~/.cache/LYNX` (veya `$XDG_CACHE_HOME` altında), macOS'ta `~/Library/Caches/LYNX`, Windows'ta ise `LYNX` ayar klasörüdür (`%APPDATA%\LYNX`).

Kırpma oturum başına bir kez, arka planda çalışır. Esnetme önbelleğinde kalan, bir saatten eski geçici dosyalar da silinir.

Bir duruma dikkat edin: bir videonun sesini Playlist'e gönderdiğinizde proje, `video-audio` içindeki çıkarılmış WAV'a işaret eder. Bir proje kullanırken o klasörü boşaltmayın. `Dosya › Hepsini topla ve kaydet` bu tür dosyaları projenin içine kopyalar.

## Bir projeyi temizlemek

Bu komutlar bir projenin dosyalarını siler ve önce sorarlar:

| Komut | Ne yapar |
|---|---|
| `Dosya › Kullanılmayan kayıtları sil ve kaydet...` | Bu projenin `Audio/Recorded` klasöründeki, hiçbir kanalın veya klibin kullanmadığı take'leri siler, sonra kaydeder. Sistemde çöp kutusu varsa oraya giderler. Önce projeyi kaydedin. Kullanmayacağı take'leri olan bir projeyi kapattığınızda LYNX SHARE aynı şeyi sorar |
| `Araçlar › Makrolar › Kullanılmayan ses kliplerini temizle` | Hiçbir Playlist track'ine yerleştirilmemiş ses kliplerini kaldırır |
| `Dosya › Hepsini topla ve kaydet` | Projenin klasörü dışındaki dosyaları içine kopyalar ve kaydeder |

Yedekler ve otomatik kayıtlar, ayar klasörünün `autosave` klasöründedir. LYNX SHARE bunları kendisi döndürür.

Bir kayıt yarıda kesilirse, projenin yanında `.<project>_temp<letters>.lynx` gibi adlandırılmış gizli bir dosya kalabilir. Bu kısmi bir kopyadır. Projenin kendisi sorunsuz açılıyorsa onu silebilirsiniz.

## Bilmekte fayda var

- Timebase, çeyrek nota başına 960 tick olarak sabittir. FL Studio projeleri buna dönüştürülür.
- Şarkı boyunca ölçü işareti değişiklikleri Project sayfasında değildir. Playlist cetveline bir ölçü işareti marker'ı ekleyin.
- `Plugin'leri ayrı süreçte çalıştır`, o andan sonra açılan plugin'lere uygulanır. Diğerlerini taşımak için projeyi yeniden açın.
- Güncelleme ayarları Microsoft Store sürümünde yoktur, çünkü Store onu günceller.
- Kısayollar bir Ayarlar sayfasında değil, `Seçenekler › Kısayolları yönet...` içindedir.
- Bazı anahtarlar bu pencerede değil, menülerdedir. `Kayıt sırasında düşük gecikme`, kayıt düğmesinin yanındaki kayıt seçenekleri menüsünde ve Mixer'ın `Diske kayıt` menüsündedir. `Klavye stili` Piano roll'un View menüsündedir.
- Plugin database bir klasördür: belgelerinizin `LYNX` klasöründeki `Plugin veritabanı`. Onu dosya yöneticisinde düzenleyebilirsiniz.

## İlgili sayfalar

- [Ses ayarı](/wiki/audio-setup/)
- [MIDI kontrolcüleri](/wiki/midi-controllers/)
- [Kısayollar](/wiki/shortcuts/)
- [Plugin'ler](/wiki/plugins/)
- [Yerleşimler](/wiki/layouts/)
