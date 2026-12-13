---
source: 034d49993c
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Araç çubuğundaki `CPU` metresi, sesin bir işlemci çekirdeğinin ne kadarını kullandığını gösterir. %100, sesin sürdüğü tüm süre boyunca bir çekirdeğin meşgul olması demektir. Üst sınıra yaklaştığında ses çatırdar. Aşağıdaki adımlar en hızlıdan en büyüğe doğru gider.

## 1. Neyin ağır olduğunu bulun

1. `Araçlar › Plugin performans monitörü...` seçeneğini açın (`CPU` metresine çift tıklamak da onu açar).
2. Şarkıyı çalın. Her plugin ya da dahili efekt bir satırdır; `Şimdi`, `Ortalama`, `Peak`, `En uzun` ve `Sıçramalar` sütunlarıyla.
3. Sıralamak için bir sütuna tıklayın. `Yalnızca plugin'ler`, LYNX SHARE'in kendi enstrümanlarını ve efektlerini gizler. `Dondur`, sayıların akmasını durdurur ki okuyabilesiniz; `Çalınca sıfırla` ise çalmaya her bastığınızda ortalamaları yeniden başlatır.
4. `En uzun` ve `Sıçramalar` sütunlarına bakın. Tek bir çağrısı tamponun süresinin yarısına yaklaşan plugin, ortalaması düşük olsa bile sesi takıldıran plugin'dir.

Ses kesildiğinde ipucu, o bloktaki en yavaş kanalı ya da efekti de söyler. Bkz. [Sorun giderme](/wiki/troubleshooting/).

## 2. Smart disable

Smart disable açık olan bir efekt ya da enstrüman, çalacak bir şeyi olmadığında çağrılmaz; bu yüzden sessizken neredeyse hiçbir şeye mal olmaz. Varsayılan olarak açıktır.

- `Seçenekler › Ses ayarları...` içinde `CPU` bölümünde `Smart disable` vardır. Kapatırsanız, her efektin kendi anahtarı ne derse desin, her efekt sürekli işlenir.
- `Yeni enstrüman plugin'leri için smart disable`, her yeni enstrüman kanalına bu anahtarı verir. Plugin, nota almadığı ve sesi 4 saniyedir sessiz olduğu sürece çağrılmaz.
- Efekt yuvasının menüsünde ve plugin penceresinin menüsünde, tek bir plugin için `Smart disable` vardır.
- `Araçlar › Makrolar › Tüm plugin'ler için smart disable'ı değiştir`, hepsi için onu bir seferde açar. Birçok efektte kapalıyken LYNX SHARE bu öğeyle ilgili bir ipucu gösterir.

Reverb gibi uzun kuyruklu bir plugin, kuyruğu sessizleşene kadar çalmaya devam eder. Kendi kendine ses çıkaran bir plugin'de (nota almayan bir enstrüman, bir gürültü üreteci) bu açık olmamalıdır.

## 3. Ağır efektler

LYNX SHARE'in kendi efektlerinin çoğu az maliyetlidir. Birkaçı diğerlerinden çok daha ağırdır; çoğunlukla çok şey modelleyenler ya da tüm tayfta çalışanlar: örneğin `Fruity Convolver`, `Ember Saturator`, `Quell Denoiser`, `Prism Multiband`, `LuxeVerb`, `Timeprism` ve uzun reverb'ler. `Kepler`, `Morphine` ve `Ogun` gibi birkaç enstrüman da ağırdır.

- Bunlardan birini her kanalda kullanmak yerine bir bus'ta kullanın.
- Yazarken ağır bir efektin kalitesini ya da oversampling değerini düşürün, dışa aktarma için yükseltin.
- `Seçenekler › Ses ayarları...` içindeki `Yeniden örnekleme kalitesi`, 64 noktada ve üzerinde daha pahalıdır. Dışa aktarma her zaman 32 noktalı sinc kullanır.
- Ağır bir kanalı dondurun: Channel Rack'te ona sağ tıklayın ve `Dondur` seçin. Bkz. [Channel Rack](/wiki/channel-rack/).

## 4. Tampon boyutu

`Seçenekler › Ses ayarları...` içinde daha büyük bir `Arabellek boyutu`, işlemciye daha fazla pay ve daha az çatırtı verir; daha küçük olanı ise bir klavye çalarken daha hızlı yanıt verir. Miks yaparken yükseltin, kayıt yaparken düşürün. Bkz. [Ses ayarı](/wiki/audio-setup/).

## 5. Render ahead

`Önceden işle (küçük arabelleklerde daha az CPU)`, `Seçenekler › Ses ayarları...` içindeki `CPU` bölümündedir. Varsayılan olarak açıktır. Kimsenin canlı çalmadığı izler başka bir iş parçacığında biraz önceden render edilir; böylece ağır bir proje küçük bir tampon tutabilir. Girişler, çaldığınız kanallar ve onların beslediği her şey gerçek zamanlı kalır. Diğer izlerden birinde yapılan bir düzenleme yaklaşık 25 ms'ye kadar geç duyulabilir. Bu sizi rahatsız ederse kapatın.

`Çok iş parçacıklı üreteç işleme` ve `Çok iş parçacıklı mikser işleme` aynı bölümdedir. Birden fazla çekirdekli bir bilgisayarda işlemci performansını artırabilirler.

## Fark ne kadar büyük?

Yazarın bilgisayarında, FL Studio'nun kendi demo projeleri Thief ve Exoplanet, LYNX SHARE ile FL Studio'da kullandıkları işlemcinin yaklaşık 0,4 katıyla çalar. Ağır reverb'li bir Live set'i, Live'daki işlemcisinin yaklaşık 0,6 katıyla çalar. Bunlar tek bir bilgisayardaki ölçümlerdir, söz değildir; geri kalanı plugin'leriniz belirler.

## İlgili sayfalar

- [Ses ayarınızı yapın](/learn/audio-setup/)
- [Sorun giderme](/wiki/troubleshooting/)
- [Channel Rack](/wiki/channel-rack/)
