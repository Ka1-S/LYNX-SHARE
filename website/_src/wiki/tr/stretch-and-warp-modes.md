---
source: 6070bc03b3
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Bir sample'ı pitch'ini değiştirmeden başka bir tempoda çalmak için LYNX SHARE onu esnetir (time-stretch). Bunu yapmanın birkaç yolu vardır ve her biri farklı bir sese uyar. Sonuç arka planda render edilir ve önbellekte tutulur; bu yüzden bir değişiklikten sonraki ilk çalma biraz zaman alabilir.

## Modu nerede seçersiniz

| Nerede | Hangi modları listeler |
|---|---|
| Channel settings penceresi, `Zaman esnetme` bölümü, `Mod` kutusu | `Yeniden örnekle`, `Genel`, `Davullar / transient'ler`, `Vokal / mono`, `Vuruş`, `Tonlar`, `Doku`, `Karmaşık` |
| [Clip-launch düzeninde](/wiki/layouts/) bir ses klibinin klip görünümü, warp modu kutusu | `Vuruş`, `Tonlar`, `Doku`, `Re-Pitch`, `Karmaşık`, `Complex Pro`, bir çizginin altında ise `Genel`, `Davullar / transient'ler`, `Vokal / mono` |
| `Araçlar › Makrolar › Tüm ses klibi kanallarını şuna geçir` ve `Seçili ses klibi kanallarını şuna geçir` | Tüm ses klipleri veya seçili ses klipleri için `Yeniden örnekle`, `Genel`, `Davullar / transient'ler`, `Vokal / mono`, `Vuruş`, `Tonlar`, `Doku`, `Karmaşık` |

Clip-launch düzeninde `Warp` düğmesi tempoyu izlemeyi açar veya kapatır. Kapalıyken sample kendi hızında çalar. Orada bir mod değişikliği yalnızca o klibi etkiler: başka klipler aynı sesi çalıyorsa, o klip kendi kopyasını alır.

## Modlar

| Mod | En iyi olduğu yer | Notlar |
|---|---|---|
| `Yeniden örnekle` (klip görünümünde `Re-Pitch`) | Pitch değişiminin sorun olmadığı sesler: kaset tarzı yavaşlatma, riser'lar veya ses efektleri | Hız ve pitch birlikte değişir. Esnetme artefaktı yoktur ve CPU'da en hafif moddur |
| `Genel` | Tam miksler, akorlar, pad'ler, aynı anda birçok sesin olduğu her şey | Her işe yarayan FL modu. Pitch'i koruyan bir sample'lı içe aktarılmış FL şarkıları genellikle bunda çalar |
| `Davullar / transient'ler` | Davul loop'ları ve vurmalı sesler, pluck'lar | Atak'ları keskin tutar. Bir davul loop'unu çok hızlandırırken `Genel` yerine bunu kullanın |
| `Vokal / mono` | Tek bir ses veya tek bir enstrüman, örneğin söylenen bir hat ya da bir bas | Tekil sesler için pürüzsüzdür. Tam miksler için değildir |
| `Vuruş` | Net vuruşları olan ritmik loop'lar | Sesi parçalara keser ve parçaları taşır. Ayarlar: `Koru` (nerede kesileceği: transient'lerde veya 1 ölçüden 1/32'ye kadar bir gridde), yavaşlatırken boşluğu neyin dolduracağı için `Loop Off / Loop Forward / Loop Back-and-Forth` ve `Geçiş zarfı` (her parça üzerinde bir fade) |
| `Tonlar` | Tek melodik hatlar, bas, solo enstrümanlar | Perdeli sese göre ayarlanmıştır. Ayar: `Tane boyutu` |
| `Doku` | Pad'ler, ambiyans, gürültülü veya karmaşık sesler, yaratıcı efektler | Granüler bir esnetme. Ayarlar: `Tane boyutu` ve `Flux` (grain'lerin zamanlamasının ne kadar rastgele değiştiği) |
| `Karmaşık` | Tüm şarkılar ve karışık materyal | Tüm miksler için genel mod. Büyük esnetmelerde davul vuruşlarını yumuşatabilir |
| `Complex Pro` | Transpoze de ettiğiniz tüm şarkılar | `Formantlar` (transpoze edilince sesin karakterinin ne kadarının korunduğu) ve `Envelope` ekler. Yalnızca klip görünümünde |

## İpuçları

- Sese uyan modla başlayın. Sonuç bulanıksa tablodaki bir sonrakini deneyin.
- Küçük bir tempo değişikliği (her iki yönde yaklaşık yüzde 10) hemen her modda çalışır. Büyük esnetmeler farkları gösterir.
- İki katı hıza çıkarılmış bir davul loop'u için `Davullar / transient'ler` veya `Vuruş`, `Genel`'dan daha iyi dayanır.
- `Re-Pitch`'in kendi transpoze özelliği yoktur, çünkü pitch'i hızını izler.
- `Doku` ve `Complex Pro`, eski ve yeni davranış için bir `Classic` ve bir `Ölçülmüş` ayarına sahiptir. 0.1.30'dan önce kaydedilmiş bir proje `Classic`'i korur. Yeni işler `Ölçülmüş` kullanır.

## FL Studio modları ve projeler

FL Studio, LYNX SHARE'den daha fazla esnetme modu listeler. FL Studio'dan gelen bir projede bir ses klibi mod adını korur ve `.flp`'ye değişmeden geri döner, ama LYNX SHARE'in modlarından en yakın olanıyla çalar: genel olanlar `Genel` olarak, davul veya transient olanlar `Davullar / transient'ler` olarak, mono veya konuşma olanlar `Vokal / mono` olarak. Slice modları `Davullar / transient'ler` gibi çalar. Motor farklı olduğu için ses FL Studio'nun kendisiyle birebir aynı olmaz.

Live set'leri, `.als` içe ve dışa aktarımı boyunca her klibin warp modunu ve warp marker'larını korur; bkz. [Ableton Live'dan geliyorsanız](/wiki/coming-from-ableton/) ve [Projeleri içe aktarma](/wiki/importing-projects/).

## İlgili sayfalar

- [Playlist](/wiki/playlist/)
- [Channel rack](/wiki/channel-rack/)
- [Ableton Live'dan geliyorsanız](/wiki/coming-from-ableton/)
