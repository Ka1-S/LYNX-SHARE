---
source: 81cb31fc74
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
LYNX SHARE sık güncellenir. Yeni bir sürüm çıktığında size söyleyebilir, kurabilir ve yeni sürüm size uymazsa öncekini geri koyabilir. Bunda hesap da yok, LYNX sunucusu da yok: sürüm listesi projenin GitHub'daki herkese açık sürümler sayfasından gelir.

## Denetim nasıl çalışır

LYNX SHARE'i ilk başlattığınızda karşılama kartı işaretli bir `Güncellemeleri otomatik denetle` seçeneği gösterir. Karta yanıt verene kadar hiçbir şey sorulmaz. Ondan sonra her açılıştan birkaç saniye sonra LYNX SHARE sürüm listesini okur ve en yeni numarayı kendi numarasıyla karşılaştırır. Liste üç saat saklanır, bu yüzden denetim bu sürede en fazla bir kez sorar.

Daha yeni bir sürüm olduğunda araç çubuğunun altındaki bir çubuk `LYNX SHARE <version> çıktı` der. Çubukta `Yenilikler`, bir `Güncelle` düğmesi (ya da `İndir...`, aşağıya bakın), `Bu sürümü atla` ve çubuğu bir sonraki açılışa kadar gizleyen bir kapatma düğmesi vardır. `Yardım › Bu sürümdeki yenilikler...` sürüm notlarını web sitesinde açar.

Otomatik denetimi kapatmak için `Seçenekler › Genel ayarlar...` yolunu açın ve `Güncellemeler` bölümünde `Güncellemeleri otomatik denetle` işaretini kaldırın. Oradaki `Şimdi denetle` ve `Yardım › Güncellemeleri denetle...` istediğiniz zaman sorar. Bir denetim başarısız olursa bunu yalnızca elle yapılan denetim size söyler; otomatik olan sessiz kalır.

## Kanallar

`Seçenekler › Genel ayarlar...` içinde, `Güncellemeler` altında iki kanal vardır. `Kararlı (yalnızca son sürümler)` yalnızca son sürümleri sunar. `Beta (test sürümleri de)` test sürümlerini de sunar; bunlar daha erken gelir ve daha çok hata içerebilir. Siz seçene kadar bir test sürümü Beta kanalını, son bir sürüm Kararlı kanalını izler. LYNX SHARE yalnızca numarası sizinkinden yüksek bir sürümü sunar. Bir derleme ve kendi sürümü aynı sürümdür, bu yüzden 0.1.34'e 0.1.34-beta sunulmaz.

## `Güncelle` ne yapar

| Derlemeniz | Ne olur |
|---|---|
| Windows kurulum dosyası | Yeni kurulum dosyasını indirir, projenizi kaydetmeyi sorar, kurar ve yeniden başlar |
| Windows taşınabilir zip | 0.1.36'dan itibaren: yeni sürümü indirir, projenizi kaydetmenizi ister, programın dosyalarını değiştirir ve yeniden başlar. Klasördeki kendi dosyalarınız kalır. Klasöre yazılamıyorsa zip İndirilenler klasörünüze gider |
| macOS | Yeni sürümü indirir, projenizi kaydetmenizi ister, uygulamayı değiştirir ve yeniden başlar. Uygulamanın klasörüne yazılamıyorsa `.dmg` İndirilenler klasörünüze gider |
| Linux AppImage | AppImage dosyasını yerinde günceller, mümkünse yalnızca değişeni indirir |
| Linux `.tar.gz` | `İndir...` sürüm sayfasını tarayıcınızda açar |
| Microsoft Store | Store günceller. Bu derlemede denetim ve güncelleme çubuğu yoktur |

Her indirme, kullanılmadan önce sürümünün `SHA256SUMS.txt` dosyasına karşı denetlenir. Hasarlı bir dosya reddedilir. Bir AppImage güncellemesinden sonra çubuk `Eski kopyayı sil...` sunar ve önce sorar.

## Önceki sürüme dönmek

`Yardım › <version> sürümüne geri dön...` (ayrıca `Seçenekler › Genel ayarlar...`, `Güncellemeler`) son güncellemeden önce sahip olduğunuz sürümü kurar. LYNX SHARE onu bilmiyorsa öğe `Önceki sürüme geri dön...` olarak görünür ve sizinkinden eski olan en yeni sürümü seçer.

1. Öğeyi seçin. LYNX SHARE hangi sürümü kuracağını söyler.
2. `Geri dön` düğmesine tıklayın. Projeniz önce kaydedilir ve yeniden başlatmadan sonra yeniden açılır.
3. Eski sürüm başlar. Otomatik denetim, bıraktığınız sürümü hemen yeniden sunmaz. `Yardım › Güncellemeleri denetle...` yine de sunar.

Daha yeni sürümle kaydedilen projeler eskisinde de açılır. Bir proje daha yeni bir sürümden geldiğinde LYNX SHARE size söyler. İçinde orada bilinmeyen bir şey varsa geri dönmeden önce `Dosya › Eski bir LYNX için kopya kaydet...` kullanın (bkz. [Kaydetme, sürümler ve yedekler](/learn/save-backups/)).

## Çevrimdışı

`LYNX_OFFLINE=1` ile ya da `--offline` seçeneğiyle hiçbir şey denetlenmez veya indirilmez. Bkz. [Gizlilik ve çevrimdışı mod](/wiki/privacy-offline/).

## İlgili sayfalar

- [Kurulum ve güncelleme](/wiki/install/)
- [Gizlilik ve çevrimdışı mod](/wiki/privacy-offline/)
- [Güncellemeler](/updates/)
- [Sorun giderme](/wiki/troubleshooting/)
