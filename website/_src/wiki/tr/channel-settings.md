---
source: 9984128a33
review: machine-translated, native review due in 0.1.36 (round 190yq)
---
[Channel Rack](/wiki/channel-rack/)'teki her kanalın bir ayar penceresi vardır. Üstteki bir şerit kanalın kendi kontrollerini taşır. Şeridin solundaki sekmeler bir sayfa seçer: enstrümanın sayfası, Sampler ve synth için `Envelope / enstrüman ayarları` ve ayar anahtarı sayfası olan `Çeşitli fonksiyonlar`. Her kanalın tek bir penceresi vardır. Başlığı, kanalın adı ve parantez içinde Mixer insert'idir.

## Nasıl açılır

- Channel Rack'te kanalın ad düğmesine tıklayın. Pencereyi kapatmak için tekrar tıklayın.
- Kanalın adına sağ tıklayın. Sampler kanalında `Sampler ayarları (pitch, envelope, ters)...`, synth'te `Synth ayarları (osilatörler, envelope, filtre)...`, penceresi olan diğer kanallarda `Kanal ayarları...` bulunur.
- Aynı menüdeki `Çeşitli fonksiyonlar (polifoni, kesme grupları, arpeggiator)...` pencereyi `Çeşitli fonksiyonlar` sayfasında açar. Her kanal için çalışır.
- Rack'e bir sample bırakın: yeni kanalın penceresi açılır. Pencerenin kapalı kalması için bırakırken `Alt` tuşunu basılı tutun.

Barındırılan bir plugin'i olan kanal, bunun yerine plugin'in kendi penceresini açar. Böyle bir kanalda `Çeşitli fonksiyonlar...` yalnızca `Çeşitli fonksiyonlar` sayfasını içeren bir pencere açar.

`Görünüm › Tüm kanal düzenleyicilerini hizala` (`Shift+F12`) açık her kanal penceresini odaktaki pencerenin yerine taşır. Klip başlatma ve Basit iş akışlarında bu öğe `Görünüm › Pencereler ve araçlar` altındadır.

## Başlık şeridi

| Öğe | Ne yapar |
|---|---|
| `AÇIK` | Kanalı açar veya kapatır (mute) |
| `PAN` | Kanalın pan değeri |
| `VOL` | Kanalın ses düzeyi |
| `PITCH` | Kanalı RANGE'in belirlediği aralık içinde ayarlar. Değer cent olarak gösterilir |
| `ARALIK` | PITCH düğmesinin her yönde kaç yarım ton ulaştığı, 0 ile 48 arası. Varsayılan 2'dir |
| `TRACK` | Kanalın üzerinden çaldığı Mixer insert'i. Başka birini seçmek için sürükleyin veya tekerleği kullanın. Çift tıklama o insert'i [Mixer](/wiki/mixer/)'da gösterir. Sağ tık menüsünde `Boş mixer kanalına ata` vardır |

Değer menüsü için bir düğmeye sağ tıklayın. PAN, VOL ve PITCH otomatikleştirilebilir. Bir sekmenin adını görmek için fareyi üzerinde tutun.

## Pencerenin başlık çubuğu

Pencere ana pencereye yerleştirildiğinde başlık çubuğunda daha fazla düğme bulunur:

| Öğe | Ne yapar |
|---|---|
| ▸ (`Plugin menüsü`) | Kanalın menüsü: `Piano Roll`, `Değiştir`, `Sil...`, preset'ler, `Ad, renk ve simge...`, `Rengi değiştir...`, `Rastgele renk`, `Ölçekleme` ve `Ayrılmış`. Pencerenin yapamadığı öğeler gri görünür. `Kanal` sütununda `Kanal durumunu farklı kaydet...`, `Kanal durumlarına göz at` ve `Boş mixer kanalına yönlendir` (`Ctrl+L`) bulunur |
| Dişli (`Üst bilgiyi göster / gizle`) | Başlık şeridini gizler veya gösterir. Her kanalın penceresi bu seçimi saklar |
| `-` (`Başlık çubuğuna daralt`) | Pencereyi başlık çubuğuna küçültür. Tüm pencere için tekrar tıklayın. Pencere bir sonraki sefer de aynı şekilde açılır |
| Preset adı ve oklar | Preset'i olan enstrümanlarda gösterilir. Liste için ada tıklayın veya oklarla ilerleyin |

Kanalı yeniden adlandırmak için başlık çubuğuna sağ tıklayın. `Ölçekleme` pencerenin boyutunu belirler: `Host` veya bir yüzde. Boyut projeyle birlikte kaydedilir.

`Ayrılmış`, pencerenin yerleştirilmek yerine kendi başına yüzüp yüzmediğini gösterir. [Settings](/wiki/settings/)'teki `Tüm yeni plugin'leri ayır` ile ayarlanır.

## Sayfalar

| Sekme | Hangi kanallarda görünür | Ne içerir |
|---|---|---|
| `Sample ayarları` | Sampler kanalları ve ses klibi kanalları | Sample ve nasıl çalındığı (aşağıya bakın) |
| `Plugin editörü` | Diğer yerleşik enstrümanlar | Enstrümanın kendi ayarları |
| `Envelope / enstrüman ayarları` | Sampler ve synth | Filtre ve pitch envelope'ları ile LFO'lar |
| `Plugin seçenekleri` | Fruity Slicer ve diğer bazı FL motorları, `Envelope / enstrüman ayarları` yerine | Sesin envelope'ları ve LFO'ları (Panning, Volume, Mod X, Mod Y, Pitch) ve filtresi |
| `Modülasyon matrisi` | Braid | Hangi envelope, LFO veya MIDI kaynağının Braid'in hangi düğmesini ne kadar oynattığı |
| `Çeşitli fonksiyonlar` | Her kanal | Seviyeler, polifoni, zaman, izleme, cut grupları, arpeggiator, echo delay |

Sampler'ın penceresi tüm sekmelerinde tek bir boyutu korur. Diğer pencereler, gösterdikleri sekmenin boyutunu alır.

## Sample sayfası

| Öğe | Ne yapar |
|---|---|
| `Dosya` satırı | Yükle düğmesi (`Sample dosyası yükle... / Sample geçmişi`), `Sample'ı Browser'da bul` ve `Sample'ı kaldır` |
| `İçerik` | FL projeleri için korunan FL'nin yükleme seçenekleri ve `Tık giderme modu` |
| `Çalma` | `Başlangıç kayması`, döngü `Başlangıç` ve `End`, `Döngü noktalarını kullan` ve `Pinpon döngü` |
| `Zaman esnetme` | `Pitch`, `Çarp`, `Zaman` ve `Mod` kutusu. Bkz. [Stretch and warp modes](/wiki/stretch-and-warp-modes/) |
| `Önceden hesaplanan efektler` | `DC ofsetini kaldır`, `Normalize et`, `Ters`, `Polariteyi ters çevir`, `Stereo geçiş`, `Stereoyu değiştir` ve `Smp başı`, `Uzunluk`, `Giriş`, `Çıkış`, `Crossfade` ile `Kırp` düğmeleri |
| Dalga formu | Sample'ı dinlemek için tıklayın. Tekerlek yakınlaştırır. Başlangıç işaretçisini ve döngü çizgilerini sürükleyin. Menüsü için sağ tıklayın: `Yeniden yükle`, `Farklı kaydet...`, `Dosyayı bul` ve `Ses editöründe düzenle` |

[Browser](/wiki/browser/)'dan bir sample'ı dalga formunun üzerine bırakmak kanalın sample'ını değiştirir.

### LYNX extras

Dalga formunun altındaki `LYNX ekstraları` grubu, FL Studio'nun sayfasında yeri olmayan Sampler kontrollerini içerir: `Gain`, `Attack`, `Decay`, `Sustain`, `Release`, `Cutoff`, `Rezonans`, filtre türü (`Low-pass`, `Band-pass`, `High-pass`, `Notch`), `Kendini kes` (yeni bir nota öncekini keser; hi-hat ve 808'ler için iyidir), `Porta` ve `Modülasyon (envelope'lar ve LFO'lar)...`.

Ses klibi kanalında `Çalma` grubu ve LYNX extras yoktur, çünkü bir Playlist klibi sample'ının tamamını çalar.

## Misc sayfası

| Bölüm | Ne içerir |
|---|---|
| `Seviye ayarı` | Başlıktaki değerlerin üzerine eklenen ofsetler: `Pan`, `Ses`, `Mod X`, `Mod Y` |
| `Polifoni` | `Maks` (aynı anda en fazla nota), `Slide` (kayma süresi), `Porta` ve `Mono` |
| `Zaman` | `Gate` (uzun notalar bu uzunluğa kesilir), `Shift` (notaları en çok bir adım geciktirir), `Swing` ve `Tam porta` |
| `Takip` | `Ses` veya `Ton`, sonra `Pan`, `Mod X`, `Mod Y` ve `Orta`: notanın velocity'sinin veya tuşunun bunları nasıl oynattığı |
| `Grup` | İki sayı kutusu, `Keser` (bu kanalın kestiği grup) ve `Kesen` (bu kanalı kesen grup), ayrıca `Kendini kes`. Bu kanalın bir notası, `Kesen` kutusunda bu kanalın `Keser` kutusundaki grup olan kanalları durdurur. `Kendini kes`, Sample sayfasındaki `Kendini kes` ile aynı anahtardır |
| `Arpeggiator` | Bölüm başlığında altı yön düğmesi (`Kapalı`, `Up`, `Down`, `Yukarı ve aşağı`, `Yukarı ve aşağı (yapışkan)`, `Rastgele`), `Zaman` (adım süresi) ve `Gate` düğmeleri, `Aralık` ve `Tekrar` sayı kutuları, `Slide` ve `Akor` listesi |
| `Echo delay / fat modu` | `Feed`, `Pan`, `Mod X`, `Mod Y`, `Pitch`, `Zaman`, `Ekolar`, `Ping pong` ve `Fat modu` |
| `Kök nota` | `Sıfırla` (C5'e), `Ana pitch'i etkinleştir`, `Tona ekle`, `İnce akort` kaydırıcısı (ortadan) ve kök notayı seçmek için bir klavye |

## İlgili sayfalar

- [Channel Rack](/wiki/channel-rack/)
- [Stretch and warp modes](/wiki/stretch-and-warp-modes/)
- [Audio editor](/wiki/audio-editor/)
- [Mixer](/wiki/mixer/)
