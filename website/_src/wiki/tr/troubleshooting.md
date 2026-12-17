---
source: bdb709abb4
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Aşağıdaki her başlık bir sorundur. Sizinki burada yoksa sondaki anlatıma göre bildirin.

## Programı başlatma

### Windows: SmartScreen ilk açılışta uyarıyor

Çalıştırılabilir dosya henüz kod imzalı değil; bu yüzden SmartScreen ilk çalıştırışınızda uyarabilir.

1. `More info` düğmesine tıklayın.
2. `Run anyway` düğmesine tıklayın.

Kurulum programı yönetici hakkı gerektirmez.

### macOS: "açılamıyor"

Uygulama Apple tarafından notarize edilmemiştir ve Developer ID imzası yoktur; bu yüzden ilk açılış için bir ek adım gerekir.

1. LYNX SHARE'i `Applications` klasörüne sürükleyin.
2. Ona sağ tıklayın (Control+tık) ve `Aç` seçin.
3. Yeniden `Aç` düğmesine tıklayın.

macOS 15 Sequoia veya daha yenisinde, bir kez açmayı deneyin, sonra `System Settings › Privacy & Security` bölümüne gidip `Open Anyway` düğmesine tıklayın. Ya da Terminal'de:

```
xattr -dr com.apple.quarantine /Applications/LYNX.app
```

macOS, ilk kayıt yapışınızda mikrofon erişimi ister.

### Linux: AppImage başlamıyor

LYNX SHARE, glibc 2.35 veya daha yenisi olan bir x86_64 sistem (Ubuntu 22.04, Debian 12, Fedora 36, güncel Arch veya Manjaro) ve X11 veya XWayland ister.

1. Dosyayı çalıştırılabilir yapın ve aşağıdaki iki komutla çalıştırın.
2. Hâlâ başlamıyorsa libfuse2'yi kurun. Paket Ubuntu 22.04'te `libfuse2`, Ubuntu 24.04'te `libfuse2t64`, Arch'ta `fuse2` ve Fedora'da `fuse-libs` adını taşır.
3. Kurmak istemezseniz bunun yerine `.tar.gz` dosyasını indirin, çıkarın ve `./install.sh` komutunu çalıştırın.

```
chmod +x LYNX-*.AppImage
./LYNX-*.AppImage
```

`./install.sh`, LYNX SHARE'i kullanıcınız için `~/.local` altına bir menü girdisiyle kurar. `./install.sh --uninstall` onu kaldırır.

### LYNX SHARE açılışı tamamlayamıyor

Bir açılış pencere hazır olmadan biterse (bir çökme, bir takılma ya da sistemin programı sonlandırması), sonraki açılış bir **güvenli başlangıç** olur. LYNX SHARE bunu kendiliğinden yapar. Hiçbir şey yapmanız gerekmez ve güvenli başlangıçtan sonraki açılış normal olur.

Güvenli başlangıç, bir açılışın son oturumdan ve plugin'lerinizden okuduklarını atlar:

- başlangıç projesi: bunun yerine boş bir varsayılan proje açılır. Komut satırında verdiğiniz bir dosya üçüncü taraf plugin'leri olmadan açılır;
- başlangıç sayfası;
- ana pencerenin kayıtlı yeri ve boyutu ile panel düzeni. İki dosya da korunur, [ayarlar klasöründe](/wiki/install/) `main-window (before safe start).txt` ve `workspace (before safe start).txt` olarak yeniden adlandırılır ve okunmaz;
- açılıştaki plugin taraması ve LV2 plugin'lerinin program içinde yüklenmesi.

`Güvenli başlatma` adlı bir bildirim bunu söyler. Projelerinize ve diğer ayarlarınıza dokunulmaz.

Bilerek güvenli başlangıç istiyorsanız, örneğin hangi plugin'in açılışı durdurduğunu bulmak için, şunu çalıştırın:

```
LYNX.exe --safe-mode
```

Seçenek her sistemde aynıdır. Bkz. [Komut satırı](/wiki/command-line/).

### Güvenli başlangıç da tamamlanmıyor

Bir güvenli başlangıç da erken durursa, sonraki **temiz başlangıç** olur. LYNX SHARE ayar dosyalarını ayarlar klasörünün içinde `Settings before the clean start <date>` adlı bir klasöre taşır ve yeni bir bilgisayardaki gibi başlar. Hiçbir şey silinmez. Diliniz, tamamlanmış kurulum, çökme geçmişi, yedekleriniz ve projeleriniz olduğu yerde kalır.

İleti, son iki açılışın tamamlanmadığını söyler. Soruna yol açan dosyayı bulmak için dosyaları yeni klasörden tek tek geri kopyalayın ve her seferinde LYNX SHARE'i başlatın. Temiz başlangıç da işe yaramazsa [bildirin](#report-a-problem) ve çökme dosyalarını ekleyin.

### LYNX SHARE'in açılmasını engelleyen bir proje

Çöken tek bir projeyse `Dosya › Üçüncü taraf plugin'ler olmadan aç...` komutunu kullanın. Her plugin ayarlarını korur. Bkz. [Plugin'ler](/wiki/plugins/).

## Ses

### Ses yok ya da yanlış ses aygıtı

1. `Seçenekler › Ses ayarları...` seçeneğini açın.
2. Bir sürücü seçin.
3. Bir çıkış aygıtı seçin.

| Sistem | Sürücüler |
|---|---|
| Windows | Windows Audio (WASAPI), DirectSound, ASIO ve dahili LYNX ASIO sürücüsü |
| macOS | Core Audio |
| Linux | PipeWire (yerel), JACK ve ALSA. İlk açılışta LYNX SHARE, bunlardan aygıtı olan ilkini açar |

ASIO bir Windows sürücü modelidir ve yalnızca Windows'ta bulunur. `Seçenekler › Kurulum sihirbazı (dil, ses, plugin klasörleri)...` da ses aygıtını sınar. Bkz. [Ses ayarı](/wiki/audio-setup/).

ASIO4ALL her program için, programın yoluna göre ayrı bir aygıt seçimi tutar. LYNX SHARE'in yeni bir kurulumu ya da başka bir klasördeki yeni bir sürümü, ASIO4ALL'ın kendi seçtiği bir aygıtla başlayabilir; bu çoğu zaman sizin arabiriminiz değildir. ASIO4ALL ile hiçbir şey duymuyorsanız `Sürücü ayarları...` düğmesine tıklayın ve arabiriminizi orada açın (diğer aygıtları da kapatın).

### Linux: ses bozuluyor

Ses thread'inin gerçek zamanlı öncelikle çalışması gerekir.

1. `Seçenekler › Ses ayarları...` seçeneğini açın ve `Durum` değerini okuyun. Thread'in gerçek zamanlı öncelik alıp almadığını gösterir.
2. Almadıysa rtkit'i kurun (`sudo apt install rtkit`, `sudo dnf install rtkit` veya `sudo pacman -S rtkit`) ya da JACK kurulumlarında olduğu gibi kendinizi gerçek zamanlı sınırı olan `ses` grubuna ekleyin.
3. Oturumu kapatıp yeniden açın.

Ayrıntılar [LINUX.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/docs/LINUX.md) içindedir.

### Ses çıtırdıyor veya kesiliyor

LYNX SHARE her kesintiyi (buffer underrun) sayar ve nedenini söyler. Araç çubuğundaki `CPU` ölçerine gelin ya da `Araçlar › Plugin performans monitörü...` seçeneğini açın. CPU yüzdesinin yanındaki kırmızı sayı, kesinti sayısıdır.

İpucu, son kesintinin nedenini söyler:

| Neden | Ne anlama gelir | Ne denenir |
|---|---|---|
| İşleme buffer'dan uzun sürdü | Bir ses bloğunun hesaplanması, sürdüğü süreden uzun sürdü. İpucu, o blokta en yavaş kanalı veya efekti adlandırır | `Seçenekler › Ses ayarları...` içinde buffer boyutunu artırın, o kanalı dondurun veya plugin'in kalitesini düşürün |
| İşleme buffer'ın sınırına yaklaştı | Yük, kesintinin çevresinde %100'e yakındı | Buffer boyutunu artırın veya en ağır kanalları dondurun |
| Sürücü veya sistem gecikmesi | Yük düşük kalırken sürücü veya sistem geç kaldı. Hiçbir plugin buna neden olmadı | Buffer boyutunu artırın, başka bir sürücü deneyin (Windows'ta arayüzün ASIO sürücüsü) ve Linux'ta gerçek zamanlı önceliği denetleyin (yukarıda) |

Her kesinti ayrıca ayarlar klasöründeki `audio-glitches.log` dosyasına, aygıt, buffer ve en ağır kanallarla birlikte yazılır.

## Plugin'ler

### Bir plugin çöküyor

Çoğu plugin çökmesi yalnızca o plugin'i kapatır: bir efekt bypass edilir, bir enstrüman susar ve LYNX SHARE ile proje çalışmaya devam eder. `Plugin çöktü` iletisi o zaman şunları sunar:

- `Yeniden yükle`, plugin'i son kayıttaki veya yedekteki ayarlarla yeniden başlatır.
- `Her zaman ayrı süreçte çalıştır: <plugin>`, onu şimdi ve her projede kendi sürecinde yeniden başlatır. Orada bir çökme LYNX SHARE'i düşüremez. Ayrı süreçteki bir plugin penceresini kendi başına açar (yerleştirilemez).

Plugin'in penceresi, editörünün yerine aynı iki düğmeyi gösterir. `Seçenekler › Plugin yöneticisi...`, her zaman ayrı süreçte çalışan plugin'leri `Ayrı süreç` sütununda listeler; birini açıp kapatmak için kutuya tıklayın.

Her plugin'i kendi sürecinde çalıştırmak için:

1. `Seçenekler › Genel ayarlar...` seçeneğini açın.
2. `Plugin'leri ayrı süreçte çalıştır (LYNX SHARE'i çökmelere karşı korur)` seçeneğini açın.
3. Projeyi yeniden açın.

Kendi sürecinde çöken veya yanıt vermeyi bırakan bir plugin susturulur. Plugin'i yeniden yüklemek için projeyi kaydedip yeniden açın. Bkz. [Üçüncü taraf plugin'ler](/wiki/plugins/).

### Bir plugin listede yok

1. `Seçenekler › Plugin tara` seçeneğini seçin.
2. Hâlâ yoksa `Seçenekler › Plugin yöneticisi...` seçeneğini açın, `Plugin klasörleri...` düğmesine tıklayın ve plugin'in klasörünü ekleyin.
3. `Başarısız` sekmesine bakın. Taramada başarısız olan bir plugin dosyası atlanır. Windows'ta nedeni `%APPDATA%\LYNX\scan-failures.log` içindedir.
4. Başarısız dosyaları yeniden denemek için `Yeniden tara...` düğmesine tıklayın.

### Bir proje kurulu olmayan bir plugin kullanıyor

Bir efektin yerini aynı işi gören bir LYNX SHARE efekti alır ve ayarları projede korunur. `Yardım › Eksik dosyalar...` eksik olanları listeler. Bkz. [Dahili enstrümanlar ve efektler](/wiki/built-in/).

### Linux'ta video çalışmıyor

Video track'leri ve `Export with video` için FFmpeg gerekir. LYNX SHARE onu nasıl kuracağınızı söyler.

## Çökme raporları

![Bir sonraki açılışta gösterilen çökme raporu sorusu; Send, Show what will be sent ve Don't send ile](/assets/img/wiki/crash-report.webp)

Çökme raporları isteğe bağlıdır. Bir çökme veya donmadan sonra, sonraki açılışta rapor gönderilip gönderilmeyeceği sorulur.

| Komut | Ne yapar |
|---|---|
| `Gönderilecekleri göster` | Tam metni gösterir |
| `Bunun yerine GitHub'da bildir` | GitHub'ın önceden doldurulmuş sorun formunu açar. Dosyaları kendiniz eklersiniz |
| `Raporun bulunduğu klasörü aç` | Rapor dosyalarını bilgisayarınızda gösterir |
| `Include file names (projects, samples)` | Kapalıyken her dosyanın yalnızca uzantısı gönderilir |
| `Sormadan her zaman gönder` | Sonraki raporları soru sormadan gönderir |

`Seçenekler › Genel ayarlar...` içindeki `Çökme raporları`, `Ask` (varsayılan), `Her zaman gönder` veya `Asla gönderme` ayarını yapar.

Bir rapor şunları içerir: LYNX SHARE sürümü, işletim sistemi, CPU, ekran kartları ve sürücüleri, ekran boyutu, ses sürücüsü ve aygıtı, çökme veya donma dosyası, oturumun son 60 adımı ve yüklenmiş üçüncü taraf plugin'lerin adları ve sürümleri.

Ses, proje, sample, bilgisayarınızın adı veya kullanıcı adınızı içermez. Sunucu hiçbir IP adresi saklamaz. Gönderilen kimlikler ayarlar klasöründeki `crash-reports\sent.log` içinde listelenir. Bir raporun silinmesini istemek için kimliğiyle bir sorun açın. Tam metin [gizlilik politikasındadır](https://github.com/Ka1-S/LYNX-SHARE/blob/main/PRIVACY.md).

## Sorun bildirme

![Report a problem penceresi: bir açıklama kutusu, isteğe bağlı bir e-posta adresi ve Send düğmesi](/assets/img/wiki/report-problem.webp)

1. `Yardım › Sorun bildir...` komutunu seçin.
2. Ne olduğunu anlatın. E-posta adresi isteğe bağlıdır; cevap istiyorsanız yazın.
3. Sorun bir çökmeyse `En yeni çökme / donma dosyalarını ve bu oturumun adımlarını ekle` kutusunu işaretli bırakın.
4. Metni denetlemek için `Gönderilecekleri göster` düğmesine tıklayın.
5. `Gönder` düğmesine tıklayın. Ondan önce hiçbir şey gönderilmez.

[github.com/Ka1-S/LYNX-SHARE/issues](https://github.com/Ka1-S/LYNX-SHARE/issues) adresinde de bir sorun açabilirsiniz.

## Bilmekte fayda var

- Bir çökmeden sonra projenizin yedek kopyaları LYNX SHARE'in autosave klasöründedir.
- Çökmede bir plugin rol oynadıysa soru, o plugin'i bundan sonra ayrı bir süreçte çalıştırmayı önerir.
- Ayarlar klasörü Windows'ta `%APPDATA%\LYNX`, macOS'ta `~/Library/Application Support/LYNX` ve Linux'ta `~/.config/LYNX` yoludur.

## İlgili sayfalar

- [Ses ayarı](/wiki/audio-setup/)
- [Üçüncü taraf plugin'ler](/wiki/plugins/)
- [Kurulum](/wiki/install/)
- [SSS](/faq/)
- [Çökme koruması](/why/#crash)
- [Performans ipuçları](/wiki/performance-tips/)
- [Projeyi destekleyin](/wiki/support/)
