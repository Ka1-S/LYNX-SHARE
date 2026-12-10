---
source: 5fd4d910c0
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
İki araç, sesi LYNX SHARE'den gerçek donanıma çıkarır. `Ses çıkış hedefi` bir insert'i ses arayüzünüzün çıkışlarına gönderir. `Donanım insert'i` ise sesi dışarı gönderen, geri alan ve mix'in geri kalanıyla hizalayan bir efekttir.

İkisi de birden fazla çıkışı ya da girişi olan bir ses aygıtı ister. Önce onu [Ses ayarı](/wiki/audio-setup/) sayfasında seçin.

## Bir insert'i bir çıkışa göndermek

1. [Mixer](/wiki/mixer/)'ı açın ve bir insert seçin.
2. Efekt panelinde en alttaki çıkış kutusuna tıklayın. Menünün başlığı `Ses çıkış hedefi`'tır.
3. `Donanım çıkışına gönder (isteğe bağlı)` seçeneğini açın. Master'da adı `Donanım çıkışı`'tur.
4. Bir `Stereo çift` ya da `Mono (tek çıkış)` altından tek bir çıkış seçin.

İnsert yine Master üzerinden çalar. Donanım çıkışı, sinyalinin fader'dan sonraki ekstra bir kopyasıdır. Master ile uyumlu kalması için geciktirilir.

Tek bir çıkış için her kanalın küçük bir menüsü vardır:

| Seçim | Dışarı giden |
|---|---|
| `L + R toplamı (mono)` | Sol ve sağ karışık. Ortadaki bir ses seviyesini korur |
| `Yalnızca sol taraf` | Sol taraf |
| `Yalnızca sağ taraf` | Sağ taraf |

`Yalnızca Master'a dön` ekstra çıkışı kaldırır. Master'da `Varsayılan çıkışa dön` ilk çifte döndürür ve `(yok)` Master'ın kendi çıkışını kapatır. Aygıtta olmayan bir seçim `(eksik)` olarak gösterilir. Listenin altındaki not, aygıtınızda yalnızca 2 çıkış olduğunda sizi uyarır.

Bunu kulaklık mix'leri, monitör kontrolcüleri ve canlı kurulumlar için kullanın. `Dosya › Dışa aktar` hepsini tek dosyaya da yazabilir: export penceresinde `Kanallar` ayarını `Donanım çıkışları, her biri bir kanal (LYNX)` yapın.

## Bir izi outboard cihazdan geçirmek

`Donanım insert'i` bir LYNX SHARE ekstrasıdır. Herhangi bir efekt gibi bir efekt yuvasına ekleyin.

| Kontrol | Ne yapar |
|---|---|
| `Gönder`, `Return` | Giden ve geri gelen seviye, her yönde 24 dB |
| `Dry/wet` | Varsayılandaki `Dry/wet` yalnızca return'ü gönderir. Orijinali karıştırmak için kısın |
| `Ters çevir` | Return'ün fazını çevirir |
| `Çıkış`, `Output mono` | Cihazınızın bağlı olduğu aygıt çıkışı, çift ya da mono olarak |
| `Giriş`, `Input stereo` | Return'ün geri geldiği aygıt girişi, çift ya da tek kanal olarak |
| `Ping` | Gidiş-dönüş süresini ölçer |

Her kurulumda bir kez yapın:

1. Çıkışı cihazınıza, cihazı da bir girişe kablolayın.
2. `Çıkış` ve `Giriş` seçin. Bunu yapana kadar editör `Cihazınızın bağlı olduğu çıkışı ve girişi seçin` der.
3. `Ping` düğmesine tıklayın. LYNX SHARE birkaç tık gönderir ve return'de dinler. Pencere gidiş-dönüş süresini sample ve milisaniye olarak, ardından `Ölçüldü: gecikme telafi edildi` gösterir.

Gidiş-dönüş süresi plugin'in gecikmesi olarak bildirilir; böylece diğer izler de aynı miktarda geciktirilir ve her şey ritimde kalır. Bir ping başarısız olursa pencere nedenini söyler: hiç tık geri gelmedi (kabloyu ve return seviyesini kontrol edin), tıklar eksikti ya da gidiş-dönüş kararlı değildi.

Ses aygıtını ya da arabellek boyutunu değiştirirseniz ölçülen süre artık uymaz. LYNX SHARE bunu fark ettiğinde `Şimdi ping at` ya da `Sonra` diye sorar ve insert `Başka bir ses kurulumu için ölçüldü` der.

## Export'lar

Cihazlar şarkıdan hızlı çalışamaz, bu yüzden normal bir export kuru sinyali bir Hardware Insert'ten geçirir, yine hizada kalacak şekilde gecikmeli. Return'ü dosyada tutmak için export penceresinde `Donanım üzerinden gerçek zamanlı render al` kutusunu işaretleyin. Export o zaman şarkı kadar sürer ve transport'a dokunulmamalıdır. Bkz. [Dışa aktarma](/wiki/exporting/).

## İlgili sayfalar

- [Mixer](/wiki/mixer/)
- [Ses ayarı](/wiki/audio-setup/)
- [Kayıt](/wiki/recording/)
