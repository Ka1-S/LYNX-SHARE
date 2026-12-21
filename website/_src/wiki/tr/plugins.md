---
source: 62388954ca
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![Plugin yöneticisinin alt kısmı; her plugin dosyasının ayrı bir süreçte incelendiğini belirten notla](/assets/img/wiki/plugin-manager-scan.webp)

LYNX SHARE, başka yapımcıların enstrüman ve efekt plugin'lerini barındırır. Onları plugin klasörlerini tarayarak bulur ve `Seçenekler › Plugin yöneticisi...` bulduklarını gösterir. LYNX SHARE'in kendi enstrümanları ve efektleri [Dahili enstrümanlar ve efektler](/wiki/built-in/) sayfasında anlatılır.

## Plugin tarama ve ekleme

1. `Seçenekler › Plugin tara` seçeneğini seçin. İlerleme ipucu çubuğunda görünür ve çalışmaya devam edebilirsiniz.
2. Plugin kendi klasöründeyse `Seçenekler › Plugin yöneticisi...` seçeneğini açın, `Plugin klasörleri...` düğmesine tıklayın, klasörü ekleyin, sonra `Yeni plugin bul` düğmesine tıklayın.
3. Plugin seçici için `F8` tuşuna basın ve plugin adının bir kısmını yazın.
4. Ona çift tıklayın veya `Enter` tuşuna basın. Enstrüman yeni bir kanal olur. Efekt seçili Mixer insert'ine girer.

İlk açılışta, karşılama kartı açıkken LYNX SHARE plugin klasörlerini arka planda tarar. `Seçenekler › Kurulum sihirbazı (dil, ses, plugin klasörleri)...` klasörleri yeniden gösterir. LYNX SHARE ayrıca her açılıştan birkaç saniye sonra yeni plugin'leri arar.

## Sisteme göre formatlar

| Sistem | Barındırılan formatlar |
|---|---|
| Windows | VST3, CLAP, VST2, JSFX |
| macOS | VST3, CLAP, Audio Units, JSFX |
| Linux | VST3, CLAP, LV2, VST2, JSFX |

VST2, macOS'ta barındırılmaz. Linux'ta Windows plugin'leri, kendinizin kurduğu [yabridge](https://github.com/robbert-vdh/yabridge) ve Wine üzerinden çalışır: yabridge'in senkronladığı klasörü plugin klasörü olarak ekleyin.

REAPER'ın efekt ve enstrüman biçimi olan JSFX betikleri her sistemde çalışır: LYNX SHARE ile 31 ücretsiz betik (chokehold'un, MIT lisansı) gelir; Browser'da `Plugin veritabanı › Efektler › JSFX` ve `Plugin veritabanı › Üreteçler › JSFX` altında ve plugin seçicide bulunur. `Documents/LYNX/JSFX` içindeki ve REAPER'ın Effects klasöründeki betikler de bulunur, `Ayarlar › Dosyalar › JSFX klasörleri` başka klasörler ekler. LYNX SHARE bir betiğin kaydırıcılarını kendi panelinde gösterir. Bir betiğin kendi grafiklerini (metreler, eğriler, klavyeler) çizen bölümü olan `@gfx` bölümü çizilmez: böyle bir betik yine de çalar, ancak onu yalnızca kaydırıcılarından ayarlarsınız.

## Plugin yöneticisi

| Kontrol | Ne yapar |
|---|---|
| Arama kutusu | Ada, yapımcıya, formata veya dosyaya göre süzer |
| `Tümü`, `Enstrümanlar`, `Efektler`, `Favoriler`, `Başarısız` | Hangi plugin'lerin listeleneceğini seçer |
| Yıldız sütunu | Favori işaretler |
| `Bit` sütunu | 32, 64 veya 32+64 (Windows) |
| `Durum` sütunu | `Tamam`, `Dosya yok` veya `Yüklenemedi` |
| `Yeni plugin bul` | Listede henüz olmayan dosyaları tarar |
| `Yeniden tara...` | Başarısız dosyaları unutur ve her dosyayı yeniden inceler |
| `Plugin klasörleri...` | Taranan klasörleri düzenler |
| `Plugin dosyası ekle...` | Tek bir plugin dosyası ekler |

Her plugin dosyası ayrı bir süreçte incelenir. Çöken veya 30 saniye takılan bir dosya başarısız olarak işaretlenir ve sonra atlanır. Windows'ta başarısız dosyalar nedenleriyle birlikte `%APPDATA%\LYNX\scan-failures.log` içinde listelenir.

Standart klasörler ve sizin eklediğiniz klasörler taranır:

- Windows: Program Files altında `Common Files\VST3`, `Common Files\CLAP`, `Common Files\VST2`, `VSTPlugins` ve `Steinberg\VSTPlugins`; ayrıca kuruluysa FL Studio'nun kullandığı klasörler.
- macOS: `VST3` ve `Components` içindeki `CLAP`, `~/Library/Audio/Plug-Ins` ve `/Library/Audio/Plug-Ins`.
- Linux: `~/.vst3`, `~/.clap`, `~/.lv2`, `~/.vst` ve `/usr/lib` ile `/usr/local/lib` altındaki aynı klasörler.

## Yerleşik ve ayrı plugin pencereleri

Bir plugin'in editörü, diğer paneller gibi ana pencerenin içinde açılır. Plugin penceresinin menüsündeki `Ayrılmış` o plugin'e kendi penceresini verir, aynı menüdeki `Her zaman üstte` ise ayrılmış bir pencereyi LYNX SHARE'in diğer pencerelerinin üstünde tutar.

`Tüm yeni plugin'leri ayır` içindeki `Seçenekler › Genel ayarlar...`, eklediğiniz her plugin'i ayrı pencerede açar. `Araçlar › Tüm plugin düzenleyicilerini şuna geçir` projedeki tüm plugin'ler için `Yerleşik` veya `Ayrılmış` ayarlar.

## Plugin'leri ayrı süreçte çalıştırma

Varsayılan olarak bir plugin LYNX SHARE'in içinde çalışır; bu yüzden çöken bir plugin programı da düşürebilir. İsteğe bağlı olarak her plugin kendi sürecinde çalışır.

1. `Seçenekler › Genel ayarlar...` seçeneğini açın.
2. `Plugin'leri ayrı süreçte çalıştır (LYNX SHARE'i çökmelere karşı korur)` seçeneğini açın.
3. Zaten açık olan plugin'lere uygulamak için projeyi yeniden açın.

Böyle bir plugin çökerse veya yanıt vermeyi bırakırsa susturulur, bir ileti görünür ve LYNX SHARE çalışmaya devam eder. O iletideki `Yeniden yükle`, plugin'i projeyi yeniden açmadan, son kayıttaki veya yedekteki ayarlarla yeniden başlatır. Plugin'in editörü kendi penceresinde açılır; yerleştirilemez ve üste sabitlenemez.

Bunu yalnızca tek bir plugin için yapmak üzere, plugin penceresinin wrapper menüsünde `Ayrı süreçte çalıştır` veya `Her zaman ayrı süreçte çalıştır: <plugin>` seçeneğini kullanın. Bir plugin'in editörü çöktüğünde görünen ileti ikincisini de sunar.

Bu Windows ve Linux'ta çalışır, macOS'ta ise 0.1.25'ten beri.

LYNX SHARE içinde çöken bir plugin kapatılır ve iletisi de `Yeniden yükle` sunar. Sonradan kanalın menüsündeki veya efekt yuvasının menüsündeki `Çöken plugin'i yeniden yükle` kullanılabilir.

## 32 bit plugin'ler (yalnızca Windows)

Windows'ta 32 bit VST2 ve VST3 plugin'leri bir köprü (`LYNX-bridge32.exe`) üzerinden çalışır. Köprü gecikme eklemez. Blok başına maliyeti küçüktür: bir test PC'sinde, 256 örneklik blok başına LYNX SHARE'in kendi işlemine göre yaklaşık 0,02-0,03 ms fazla; ayrı bir işlemde çalışan 64 bit bir plugin ile aynı. İçinde çöken plugin kendi kendine durur, LYNX SHARE çalmaya devam eder. Köprülenmiş bir plugin'in editörü kendi penceresinde açılır; yerleştirilemez ve üste sabitlenemez. Bir plugin'in hem 32 bit hem 64 bit derlemesi kuruluysa plugin penceresinin `Bit boyutu` bölümündeki `Plugin seçenekleri` hangisinin yükleneceğini seçer.

## Plugin performans monitörü

![Plugin performans monitörü: her enstrüman ve efekt için işlem süresindeki payıyla bir satır](/assets/img/wiki/plugin-monitor.webp)

`Araçlar › Plugin performans monitörü...` her enstrümanı ve efekti aldığı işlem süresiyle listeler: anlık, ortalama ve tepe değerde. %100, sesin sürdüğü tüm süre boyunca bir işlemci çekirdeğinin meşgul olması demektir.

| Ayar | Ne yapar |
|---|---|
| `Bul` | Plugin'e, kanala veya insert'e göre süzer |
| `Yalnızca plugin'ler` | LYNX SHARE'in kendi enstrümanlarını ve efektlerini gizler |
| `Dondur` | Sayıların güncellenmesini durdurur |
| `Çalınca sıfırla` | Her çalma başladığında ortalamaları ve tepeleri yeniden başlatır |
| `Sıfırla` | Ortalamaları ve tepeleri şimdi temizler |

## Bir enstrümanın çıkışlarını ayrı insert'lere gönderme

Birden fazla çıkışı olan bir enstrüman plugin'i, her çıkışı kendi Mixer insert'inde çalabilir. Plugin penceresinde `Plugin seçenekleri`'e, sonra `İşleme` sekmesine tıklayın. `Bağlantılar` altında her çıkışın onu açıp kapatan bir ışığı ve bir sayısı vardır: kanalın kendi insert'inden kaç insert sonrasında çaldığı. `Çıkışları otomatik eşle` her çıkışa bir sonraki insert'i verir, `Sıfırla` varsayılanlara döner.

## FL Studio'nun kendi plugin'leri

FL Studio'nun yerel plugin'leri, örneğin Sytrus, Harmor ve Patcher, yalnızca FL Studio içinde çalışır. Onları LYNX SHARE'de kullanmak için FL Studio ile birlikte gelen plugin sürümünü kullanın. Windows'ta `FL Studio VSTi` içinde `FL Studio VSTi (Multi)` ve `C:\Program Files\Common Files\VST2` olarak kurulur. macOS'ta bir Audio Unit'tir.

1. Plugin'leri tarayın. İkisi de Image-Line üreticisiyle enstrüman olarak görünür. İlk tarama biraz sürebilir, çünkü FL Studio'nun tamamı plugin'in içinde başlar.
2. `FL Studio VSTi` plugin'ini bir kanala ekleyin ve penceresini açın. FL Studio'nun kendi penceresini, Channel Rack'i, Mixer'ı ve browser'ıyla açmak için FL Studio logosuna tıklayın.
3. FL Studio'nun Channel Rack'inde bir enstrüman ekleyin. Yeni bir FL Studio plugin'i boş bir Sampler ile başlar ve siz bir tane ekleyene kadar ses çıkarmaz. LYNX SHARE'den gelen notalar, FL Studio'nun Channel Rack'inde seçili kanalı çalar.
4. FL Studio'nun kendi pattern'leri, LYNX SHARE çaldığında, LYNX SHARE'in temposunda çalar.

FL Studio içinde kurduğunuz şey LYNX SHARE projesiyle birlikte kaydedilir. `FL Studio VSTi (Multi)` ayrı insert'lerde çalabilen 16 stereo çıkışa sahiptir (yukarıdaki bölüme bakın). FL Studio lisansınız, hangi FL plugin'lerinin içinde çalışacağını belirler. LYNX SHARE, FL Studio'nun plugin dosyalarını kendi başına yüklemez.

FL Studio plugin'i `Yüklenemedi` olarak listeleniyorsa, ona `Seçenekler › Plugin yöneticisi...` içinde sağ tıklayın ve `Tekrar dene (bu dosyayı şimdi tara)` seçeneğini seçin.

## LYNX'in kendi pluginleri başka DAW'larda

LYNX SHARE'in kendi efektleri ve enstrümanları, örneğin Facet EQ, Apex Limiter, LYNX Tune ve LYNX Model, başka DAW'lar için plugin olarak da gelir. [Sürümler sayfasında](https://github.com/Ka1-S/LYNX-SHARE/releases) ayrı ve isteğe bağlı bir indirmedir: Windows, macOS ve Linux için `LYNX-Plugins-<version>`.

- Bütün pluginler tek bir CLAP dosyasında, `LYNX Plugins.clap` içindedir. Kısa bir liste VST3 olarak, Linux'ta ise LV2 olarak da gelir.
- Paketteki enstrümanlar: LYNX FM10, LYNX Model, LYNX Fourfold, LYNX Wavecoil ve LYNX Duoloom.
- Windows'ta `LYNX-Plugins-<version>-win-x64.7z` dosyasını alın (yaklaşık 20 MB). `.zip` (yaklaşık 190 MB) aynı dosyaları içerir.
- Arşivdeki kurulum betiğini çalıştırın (Windows'ta `install.cmd`, macOS ve Linux'ta `install.sh`), ardından DAW'ınızda pluginleri yeniden tarayın.
- Bir plugin LYNX SHARE içindekiyle aynı editörü açar ve durumu LYNX SHARE'de proje olarak açılır.

Tam liste [PLUGINS-PACK.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/docs/PLUGINS-PACK.md) dosyasındadır.

## Plugin database klasörü

[Browser](/wiki/browser/)'daki Plugin database'in klasörleri, plugin seçici ve plugin menüleri diskte bir klasördür: Belgeler klasörünüzdeki `LYNX/Plugin database`. Açmak için Browser'da `Plugin veritabanı`'e sağ tıklayıp `Aç`'ı seçin.

- `Efektler` ve `Üreteçler`, plugin başına bir `.lynxplugin` dosyası tutar. Klasörler ve alt klasörler (4 seviyeye kadar) oluşturup dosyaları içine taşıyın.
- Menülerdeki plugin'i yeniden adlandırmak için dosyayı yeniden adlandırın. Plugin'i menülerden çıkarmak için dosyayı silin. Plugin kaldırılmış olmaz.
- `Kurulu`'da her plugin için bir kayıt vardır. Bir plugin'i geri getirmek için birini `Efektler` veya `Üreteçler` içine kopyalayın.

## Plugin'leri olmadan proje açma

`Dosya › Üçüncü taraf plugin'ler olmadan aç...`, açılmayan veya yüklenirken çöken bir proje için, bir LYNX SHARE projesini tüm üçüncü taraf plugin'ler kapalı olarak açar. Plugin'lerin kayıtlı ayarları korunur. `Dosya › Plugin'leri yeniden aç...` onları yeniden açar.

## Bir plugin kurulu olmadığında

LYNX SHARE aynı plugin'i önce tanımlayıcısıyla, sonra dosyasıyla, sonra adıyla arar. VST2 ile kaydedilmiş bir proje aynı ürünün VST3'üyle açılır, tersi de geçerlidir; ancak o zaman plugin varsayılan ayarlarıyla çalar.

Bir efekt hiç kurulu değilse aynı işi gören bir LYNX SHARE efekti yuvasını alır ve orijinal projede kalır. Plugin'in kayıtlı ayarları okunabiliyorsa yedek efekt eşleşen ayarlarla başlar. Anahtar, `Eksik plugin'lerin yerine LYNX SHARE karşılıklarını kullan` içindeki `Seçenekler › Genel ayarlar...`'tir. Bkz. [Dahili enstrümanlar ve efektler](/wiki/built-in/). `Yardım › Eksik dosyalar...` yerine konan plugin'leri listeler.

## Bilmekte fayda var

- Barındırılan bir plugin'in penceresinde bir preset çubuğu vardır: plugin'in kendi programları, preset'leriniz, `Preset kaydet...`, `Preset dosyası yükle...` ve `Preset dosyası dışa aktar...`. `.fxp`, `.fxb` ve `.vstpreset` dosyaları yalnızca LYNX SHARE'in içinde çalışan bir plugin'e yüklenir, ayrı bir süreçte çalışana yüklenmez.
- Monitör yalnızca penceresi açıkken ölçer.
- Bir plugin penceresi odaktayken, plugin'in kullanmadığı bir tuş yazı klavyesi piyanosunu çalar. Windows'ta, pencere başlığındaki klavye düğmesi kapalıyken LYNX SHARE tuşları, kısayollar dahil, plugin'den önce işler.
- Bir VST3 plugin'in kendi parametre menüsü, `Otomasyon klibi oluştur` gibi LYNX SHARE öğeleriyle başlar. Bkz. [Otomasyon](/wiki/automation/).
- Bir plugin'in `MPE` bölümünde `MIDI` altındaki `Plugin seçenekleri`, her notayı kendi MIDI kanalından gönderir. Bkz. [MIDI kontrolcüleri](/wiki/midi-controllers/).
- Eksik enstrümanların yerine henüz bir şey konmaz. Eksik bir enstrüman plugin'i, kanal adına göre seçilen dahili bir synth olur.

## İlgili sayfalar

- [Dahili enstrümanlar ve efektler](/wiki/built-in/)
- [Browser](/wiki/browser/)
- [Mixer](/wiki/mixer/)
- [Sorun giderme](/wiki/troubleshooting/)
