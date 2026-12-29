---
source: 24c6b0d901
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
`Dosya › Aç...` (`Ctrl+O`), LYNX SHARE'in kendi `.lynx` projelerini ve ayrıca `.flp`, `.als`, `.flm`, `.dawproject`, `.band`, `.blx`, `.mmp`, `.mmpz`, `.mid`, `.zip` ve tracker modülü (`.mod`, `.xm`, `.s3m`, `.it`) dosyalarını açar. Başka bir programdan gelen proje bir içe aktarmadır: yeni, kaydedilmemiş bir LYNX SHARE projesi olur ve özgün dosyaya asla yazılmaz.

## Başka bir programdan proje açma

1. `Dosya › Aç...` komutunu seçin ve `.flp`, `.als`, `.flm`, `.dawproject`, `.band`, `.blx`, `.mmp`, `.mmpz`, `.mid`, `.zip` veya tracker modülü (`.mod`, `.xm`, `.s3m`, `.it`) dosyasını seçin.
2. LYNX SHARE projenin plugin'lerini ve sample'larını ararken bekleyin.
3. Bir şey bulunamadıysa `Eksik dosyalar` penceresi açılır. Onu sample'larınıza yönlendirin ya da kapatın.
4. Başlık çubuğu artık projenin nereden geldiğini gösterir, örneğin "(imported from FL Studio)".
5. `Dosya › Kaydet` komutunu seçin. LYNX SHARE bir `.lynx` dosyasının nereye yazılacağını sorar.

## Neler geçer

| Format | Dönüştürülenler | Dönüştürülmeyenler |
|---|---|---|
| `.flp` (FL Studio) | Kanallar, sample'lar, pattern'ler, slide ve porta notaları, tüm aranjmanlar, marker'lar, ölçü işareti değişiklikleri, otomasyon, kontrolcü bağlantıları, yönlendirmeli Mixer, sidechain'ler, track EQ'su ve yerel efektler | FLEX paketleri şifrelidir ve asla açılmaz. Bir FLEX kanalı, preset adına göre seçilen bir synth patch'i alır |
| `.als` (Live 11 ve 12) | MIDI, ses, grup ve return track'leri, tempo, ölçü işareti, locator'lar, loop, ses seviyesi, pan, mute, solo ve otomasyonlarıyla send'ler, Session klipleri ve sahneler, warp marker'ları, rack'ler ve Drum Rack'ler ve Live'ın kendi cihazlarının çoğu (EQ Eight, Compressor, Glue Compressor, Reverb, Hybrid Reverb, Delay, Grain Delay, Auto Filter, Saturator, Roar, Utility, Simpler, Drift, Operator, Wavetable ve daha fazlası) LYNX SHARE'in kendi cihazları olarak | Live'ın LYNX SHARE karşılığı olmayan cihazları (Amp, Cabinet, Beat Repeat, Vocoder ve diğerleri) atılır ve listelenir |
| `.flm` (FL Studio Mobile) | Tempo, ölçü işareti, kanal başına bir mixer insert'i, şerit başına bir Playlist track'i, pattern'ler, ofset ve pitch'li ses klipleri, davul kit'leri, DW Sampler ve `.dwp` programları, Slicer, MiniSynth, Transistor Bass, 3x Osc, GMSynth ve SuperSaw, efektler, otomasyon ve akor setleri | Diğer FLM generator'ları dahili synth ile çalar |
| `.dawproject` (Bitwig Studio, Studio One, Cubase ve diğer uygulamalar) | Track'ler, klasörler, klipler, notalar, warp marker'larıyla ses, otomasyon, tempo, marker'lar, send'li mixer, klip gridine giden sahneler ve durumlarıyla VST3, VST2 ve CLAP plugin'leri. Formatın EQ, compressor, gate ve limiter'ı LYNX SHARE'in kendi cihazları olur | Nota efektleri, nota başına ifadeler ve diğer uygulamanın kendi cihazları içe aktarma raporunda listelenir |
| `.band` (GarageBand 10, iOS için GarageBand) | Track'ler, MIDI ve ses region'ları, tempo, ölçü işareti, tonalite, marker olarak bölümler, seviye, pan ve mute, Basit iş akışı track'leri olarak. iOS için GarageBand'de yapılan Sampler enstrümanları | Enstrüman track'leri dahili synth'i ve davulları çalar. Drummer region'ları, take klasörleri ve tempo değişiklikleri listelenir. GarageBand 11 ve öncesinin projeleri okunamaz |
| `.blx` (BandLab) | Loop'larıyla track'ler, MIDI ve ses region'ları, tempo, ölçü işareti, tonalite, ses seviyesi, pan ve mute, ses seviyesi ve pan otomasyonu ve yaygın efektler, Basit iş akışı track'leri olarak | Enstrüman track'leri dahili synth'i ve davulları çalar. Diğer efektler ve Mastering preset'i dışarıda bırakılır ve listelenir. Yalnızca uydurma projelerde test edildi |
| `.mid` | Notalar, ölçü işaretleri ve her tempo değişikliği | Bir MIDI dosyası ses taşımaz: kanallar LYNX SHARE synth'ini ya da bir MIDI Out kanalı alır |
| `.mmp`, `.mmpz` (LMMS 1.2 ve 1.3) | Song Editor track'leri ve pattern'ler, pattern olarak Beat/Bassline editörü, sample track'leri, ses seviyesi, pan, pitch, mixer seviyeleri ve tempo otomasyonu, send'li FX mixer; TripleOscillator 3x Osc'ta, AudioFileProcessor Sampler'da, Kicker LYNX Kick'te, Sf2 Player LYNX Soundfont'ta, VeSTige VST plugin'i olarak | Diğer enstrümanlar boş Sampler kanalları olur; LADSPA efektleri, LMMS efektlerinin çoğu, DrumSynth sample'ları, controller'lar ve nota pitch bend'leri içe aktarma raporunda listelenir |
| `.mod`, `.xm`, `.s3m`, `.it` (tracker modülleri) | Sample'larıyla Sampler kanalları olarak enstrümanlar, pattern'ler, Playlist olarak sıra listesi, hız ve tempo, nota ses düzeyi, pan, gecikme ve kesme; kanalın olayları olarak ses düzeyi ve pan değişiklikleri (MOD ve XM), notaların pitch eğrileri olarak slide'lar, vibrato, arpej ve pitch zarfları | Diğer efektler ve enstrüman zarfları içe aktarma raporunda sayılır. `Görünüm › Tracker` notaları tracker usulüyle düzenler |
| `.zip` | FL Studio'nun sıkıştırılmış loop paketi veya sample'larıyla dışa aktarılmış bir proje: kendi klasörüne çıkarılır, sonra içindeki proje sample'larıyla açılır | |

Bir `.flp` veya `.dawproject` içindeki üçüncü taraf VST2, VST3 ve CLAP plugin'leri ile bir `.als` içindeki VST2 ve VST3 plugin'leri, aynı plugin bilgisayarınızda kuruluysa kaydedilmiş durumlarıyla yüklenir.

## FL Studio'nun kendi plugin'leri

FL Studio'nun generator'ları ve efektleri yüklenmez. LYNX SHARE onların kaydedilmiş ayarlarını okur ve yeniden oluşturduğu motorlarda çalar. Her motorun bir kalite seviyesi vardır: `Exact` (denenen her durumda orijinalle birebir aynı) seviyesinden `Placeholder` (ayarlar korunur ama plugin sessizdir ya da sesi olduğu gibi geçirir) seviyesine kadar. Seviyeler [FL Studio'dan geliyorsanız](/wiki/coming-from-fl-studio/) sayfasında açıklanmıştır.

Bir `.flp` açmak FL Studio kurulu olmadan da çalışır. Bazı motorlar, çalışma anında kendi FL Studio kurulumunuzdan okunan wave'lere, sample'lara veya impulse'lara ihtiyaç duyar.

FL Studio'nun "FL Studio Mobile Rack" plugin'ini kullanan bir `.flp` (FL Studio Mobile'ın kendi "Save as FLP"si her enstrüman track'i için bir tane yazar), enstrümanını ve efektlerini bir `.flm` ile aynı motorlarda çalar; "FL Studio Mobile Rack FX" efekti de öyle. Bir davul kiti veya birkaç enstrümanlı bir rack hâlâ dahili synth ile çalar.

## FL Studio Mobile fabrika sesleri

Bir `.flm` dosyasının kullandığı fabrika sesleri (davul kit'leri, DirectWave programları, SoundFont'lar, GMSynth wave'leri) FL Studio Mobile'a aittir ve LYNX SHARE ile asla dağıtılmaz. LYNX SHARE onları uygulamanın kendi kopyanızdaki `Resources` klasöründe arar: `Ayarlar › Dosyalar › FL Studio Mobile kaynakları` altına ekleyin (onun üstündeki klasörü veya bir FL Studio kurulum klasörünü seçmek de işe yarar). FL Studio'nun kurulumu bunların yalnızca bir kısmını içerir ve sizin klasörlerinizden sonra aranır. Hâlâ eksik olan dosyalar Missing files penceresinde listelenir.

## Eksik sample'lar

![Missing files penceresi Samples sekmesinde: bulunan dosyalar yeşil, eksik olanlar kehribar rengi; Search folder, Locate ve Skip ile](/assets/img/wiki/missing-files.webp)

`Sample'lar` sekmesi bulunamayan her sample'ı, kaydedilmiş yolu ve onu neyin kullandığıyla birlikte listeler.

| Komut | Ne yapar |
|---|---|
| `Klasörde ara...` | Eksik tüm sample'lar için bir klasörü ve alt klasörlerini arar |
| `Bul...` | Bir sample'ın nerede olduğunu sorar. Aynı klasörde bulunan diğerleri de alınır |
| `Atla` | Sample'ı dışarıda bırakır. Kanalı sessiz kalır |

`Uygula`, bulunan dosyaları kullanır.

`Otomatik bulundu` sekmesi, LYNX SHARE'in kendiliğinden başka bir klasörde bulduğu dosyaları listeler. Yeni yerleri korumak için projeyi kaydedin.

## Sample'lar eksik olduğunda

Bir proje sample'larına yolları üzerinden işaret eder. Bir projeyi başka bir sürücüye veya bilgisayara taşıdığınızda bu yollar artık doğru olmayabilir. LYNX SHARE bunu kendiliğinden onarmaya çalışır ve geriye kalanı size söyler.

### Nerede arar

Bir `.lynx` projesi açıldığında, kaydedilmiş yolunda olmayan her sample, projenin kendi klasöründen başlayarak şu sırayla dosya adıyla aranır:

1. projenin klasörünün kendisi,
2. `samples`, sonra `Sample'lar`,
3. `Ses`,
4. `Audio/Recorded`.

Projeye göre göreli bir yolla kaydedilmiş bir sample, proje klasöründen alınır. İlk eşleşme kazanır.

Hâlâ bir şey eksikse `Eksik dosyalar` penceresi açılır. O zaman şurada, sormadan arar:

- projenin klasörü ve içe aktarılan bir `.flp`'nin klasörü,
- `Aradığım klasörleri hatırla` işaretliyse daha önce aradığınız klasörler,
- `Seçenekler › Dosya ayarları (arama klasörleri)...` içindeki klasörler (`Eksik sample'lar için arama klasörleri` ve `Browser klasörleri`), her biri alt klasörleriyle.

Bu yolla bulduğu dosyalar `Otomatik bulundu` sekmesinde görünür. Siz `Uygula`'a tıklayana kadar projede hiçbir şey değişmez; dosyalar açılış sırasında bulunduysa yalnızca kaydetmeniz yeterlidir.

Arama dosya adına göredir. İki farklı dosya aynı ada sahipse doğrusunun bulunduğundan emin olun.

### Geri kalanla ne yapmalı

- `Klasörde ara...` eksik olan her şey için bir klasörü ve alt klasörlerini tarar. `Durdur` aramayı bitirir.
- `Bul...` bir sample'ın nerede olduğunu sorar. Aynı klasördeki diğer eksik sample'lar da alınır.
- `Atla` bir sample'ı dışarıda bırakır. Kanalı sessiz kalır.
- `Uygula` bulunanları kullanır, `Değiştirmeden kapat` her şeyi olduğu gibi bırakır. `Yardım › Eksik dosyalar...` pencereyi sonradan yeniden açar.

### Bir projeyi bir arada tutmak

Sample'lar bulunduktan sonra `Dosya › Hepsini topla ve kaydet`, projenin klasörünün dışında duran her dosyayı içindeki `Samples/Imported` klasörüne kopyalar, projeyi kopyalara yönlendirir ve kaydeder. Projenin klasöründe zaten bulunan dosyalar yerinde kalır, bu bilgisayarda olmayan dosyalar dışarıda bırakılmış olarak listelenir. Proje hiç kaydedilmediyse LYNX SHARE önce nereye kaydedileceğini sorar. `Dosya › Her zaman topla ve kaydet` aynısını her kayıtta yapar.

Bunu bir projeyi taşımadan önce yapın: klasör o zaman ihtiyaç duyduğu her şeyi içerir.

### İlgili

- [Ayarlar](/wiki/settings/)
- [Kaydetme, sürümler ve yedekler](/learn/save-backups/)

## Eksik plugin'ler

LYNX SHARE her üçüncü taraf plugin'i önce tanımlayıcısıyla, sonra dosyasıyla, sonra adıyla arar. VST2 ile kaydedilmiş bir proje aynı ürünün VST3'üyle açılır, tersi de geçerlidir; ancak varsayılan ayarlarla.

Bir efekt kurulu değilse, aynı işi gören bir LYNX SHARE efekti yuvayı alır: reverb yerine reverb, kompresör yerine kompresör.

- Yuva, LYNX SHARE rozetiyle birlikte orijinal plugin'in adını gösterir.
- Kaydedilmiş durum okunabiliyorsa ayarlar çevrilir. Aksi halde yerini tutan efekt varsayılan bir preset'ten başlar. Ürünlerin, yerlerini tutanların ve her biri için nelerin çevrildiğinin tablosu [PLUGIN_FALLBACK.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/docs/PLUGIN_FALLBACK.md) içindedir.
- Orijinalin parametrelerinin otomasyonu korunur ama yerini tutanı yönetmez.
- Orijinal plugin'in referansı ve durumu projede kalır. Plugin kurulduktan sonra proje onunla yeniden açılır.
- Yerini tutan bir yuvanın sağ tık menüsündeki `Bu projedeki tüm LYNX SHARE yedeklerini bypass et`, hepsini tek seferde kapatır.

Anahtar, `Seçenekler › Genel ayarlar...` altındaki `Eksik plugin'lerin yerine LYNX SHARE karşılıklarını kullan` seçeneğidir ve varsayılan olarak açıktır. Kapalıyken eksik efektin yuvası mixer'dan çıkarılır. Eksik enstrümanın yerine bir şey konmaz. Kanal adına göre seçilen bir preset'le dahili synth olur.

Gerçek plugin'i geri almak için onu kurun, `Seçenekler › Plugin tara` seçeneğini seçin, sonra projeyi yeniden açın.

## MIDI dosyaları

![Import MIDI data penceresi: track'ler, kanallar, kanal türü ve seçenekler](/assets/img/wiki/midi-import-dialog.webp)

`Dosya › Aç...` bir MIDI dosyasından yeni bir proje oluşturur. `Dosya › İçe aktar › MIDI dosyası...` önce neyin alınacağını seçtiğiniz `MIDI verisi içe aktar` penceresini açar.

| Ayar | Ne yapar |
|---|---|
| `Hangi izler içe aktarılsın?` | Tüm track'ler ya da biri |
| `Hangi kanallar içe aktarılsın?` | Bir MIDI kanalını dışarıda bırakmak için ona tıklayın. Sağ tık yalnızca onu tutar |
| `Kanal türü` | `LYNX SHARE synth` veya `MIDI Out` |
| `Yeni proje başlat` | Boş bir proje başlatır. Kapalıyken: açık olana ekler |
| `İz başına bir kanal oluştur` | Kapalıyken: MIDI kanalı başına bir kanal |
| `Yeni kanallar için mixer kanalları ata` | Yeni kanalları ardışık mixer insert'lerine yönlendirir |
| `Ölçü işaretlerini içe aktar` | Dosyanın ölçü işareti projenin ölçü işareti olur |

[Piano roll](/wiki/piano-roll/)'daki `Ctrl+M`, bir MIDI dosyasını geçerli kanala içe aktarır.

## Başka bir projeden track'leri içe aktarma

`Dosya › İçe aktar › Başka bir projeden izler...` başka bir projenin track'lerini, açık projeyi kapatmadan içine getirir. `Dosya › Aç...` komutunun okuduğu her formatı okur.

1. Projeyi seçin. Bir pencere onun Playlist track'lerini ve her birinin içerdiklerini listeler.
2. İstediğiniz track'leri işaretleyin.
3. `Mixer insert'leri ve efektlerle` ve `Otomasyonla` seçeneklerinin de gelip gelmeyeceğini ve `Şuraya yerleştir` ile şarkı başına mı yoksa zaman seçiminin başına mı konulacağını seçin.
4. İçe aktarmak için tıklayın. Yeni track'ler, kanallar, pattern'ler ve insert'ler tek adım olarak gelir; yani tek bir geri alma hepsini geri götürür.

## Bilmekte fayda var

- `Yardım › Eksik dosyalar...` pencereyi sonradan yeniden açar. `Yardım › Son proje içe aktarma raporu` neyin yaklaşık karşılandığını, dışarıda bırakıldığını veya kurulu olmadığını listeler.
- Bir Live set'inin Session klipleri, Klip başlatma iş akışının klip gridine gider. `Seçenekler › Genel ayarlar...` içindeki `Live setlerinin oturum klipleri` onları bunun yerine Playlist'e yerleştirir.

## İlgili sayfalar

- [Dosya formatları](/wiki/file-formats/)
- [FL Studio'dan geliyorsanız](/wiki/coming-from-fl-studio/)
- [Ableton Live'dan geliyorsanız](/wiki/coming-from-ableton/)
- [Plugin'ler](/wiki/plugins/)
- [Dışa aktarma](/wiki/exporting/)
