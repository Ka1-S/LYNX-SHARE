---
source: e5e47ce72e
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Bir fader ölçeri bir sesin belirli bir anda ne kadar yüksek olduğunu gösterir. Bütün bir şarkıyı değerlendirmek için ayrıca zaman içinde ne kadar yüksek hissettirdiğine de bakmanız gerekir. LYNX SHARE ikisine de sahiptir: Mixer'ın peak ölçerleri ve yayıncıların ile streaming servislerinin kullandığı standardı izleyen bir loudness ölçer (ITU-R BS.1770-4, EBU R 128'deki gibi).

## Terimler

| Ad | Ne anlama gelir |
|---|---|
| Peak | Tek bir sample'ın en yüksek seviyesi. Mixer ölçerleri bunu kısa bir hold ve kırmızı bir clip ışığıyla gösterir |
| True peak (dBTP) | Sesin sample'lar arasında ulaştığı en yüksek seviye; 4 kat oversampling ile bulunur. Sample peak'ten yüksek olabilir ve bir dönüştürücünün veya MP3 encoder'ın clip yapabileceği değer budur |
| LUFS | Tam ölçeğe göreli loudness birimleri. Ses, kulağın duyduğu şekilde ağırlıklandırılır, bu yüzden bas daha az sayılır. Daha yüksek (0'a daha yakın) daha gürültülüdür |
| Momentary | Son 0,4 saniyedeki loudness |
| Short-term (`S`) | Son 3 saniyedeki loudness |
| Integrated (`I`) | Son sıfırlamadan beri bütün şarkının loudness'ı. Sessizlik ve çok sessiz bölümler dışarıda bırakılır |
| LRA | Loudness aralığı: loudness'ın şarkı boyunca ne kadar oynadığı, LU cinsinden. Düz bir pop master'ın aralığı küçük, bir film miksinin büyüktür |
| Correlation | Sol ve sağ tarafın ne kadar uyuştuğu: +1 mono, 0 geniş, 0'ın altı faz dışı demektir ve mono çalmada ses kaybolur |

## Master'ı ölçmek

1. `Seçenekler › Mixer` seçeneğini açın ve `Master'ın yanında ses yüksekliği ölçer (LYNX)` anahtarını açın. Mixer'ın menüsünde de vardır.
2. Master kırmızıya girmeden bütün şarkıyı çalın.
3. Master şeridinin yanındaki panelde `S`, `I` ve `TP` değerlerini okuyun. `S` short-term loudness, `I` son sıfırlamadan beri integrated loudness ve `TP` true peak'tir. Baştan başlamak için `Sıfırla`'e tıklayın.

Panel, integrated loudness için çubuğu kesen bir çizgiyle çubuklar çizer. Yeterli ses ölçülene kadar bir değer hiçbir şey göstermez; short-term değeri için en az 3 saniye. Ölçer varsayılan olarak kapalıdır ve kapalıyken CPU harcamaz.

Mixer'ın `Görünüm` menüsünde ayrıca her şeridin altına en yüksek peak'i yazan `Ölçerlerin altında tepe değerleri (LYNX)` ve `Korelasyon çubukları (LYNX)` vardır. Bir ölçere `Alt+click` yapmak tüm clip ışıklarını ve peak hold'ları bir seferde temizler.

## Apex Limiter'daki tam ölçer

Momentary, short-term ve integrated loudness'ı, loudness aralığını ve peak'i görmek için Apex Limiter'da `LUFS`'a tıklayın. Bir `Loudness hedefi` kutusu çubuklara bir çizgi çizer. Seçenekleri `-23 LUFS`, `-18 LUFS`, `-16 LUFS`, `-14 LUFS`, `-11 LUFS` ve `-9 LUFS`'tur. Bir anahtar sample peak ile true peak arasında seçim yapar ve `Sıfırla` ölçümü yeniden başlatır. Bkz. [Plugin'ler](/wiki/plugins/).

## Hedefiniz ne olmalı

| Nerede çalacak | Yaygın bir hedef |
|---|---|
| Streaming servisleri | Yaklaşık -14 LUFS integrated. Birçoğu daha gürültülü şarkıları bu seviyeye yakın bir değere indirir |
| Avrupa'da yayın, TV ve radyo | -23 LUFS integrated (EBU R 128) |
| Gürültülü kulüp veya indirme master'ları | -11 ila -9 LUFS; bu çok az dinamik aralık bırakır |
| Hepsi için | -1 dBTP altında true peak, böylece dönüştürülen dosya clip yapmaz |

Hedefler kanun değil, rehberdir. Farklı servisler farklıdır ve bunları değiştirirler. Teslim ettiğiniz servisi kontrol edin. Daha düşük bir sayı daha kötü bir şarkı demek değildir: çok gürültülü hedeflerseniz vuruş gücünü kaybedersiniz ve servis onu yine de kısar.

Bir hedefe ulaşmak için ölçer çalışırken miks yapın, sonra bir limiter ya da `Dosya › Dışa aktar › Masterla...` (`Ctrl+Alt+M`) kullanın. Master export `-9 LUFS`, `-11 LUFS`, `-14 LUFS`, `-16 LUFS` ve `-23 LUFS` seçeneklerini sunar. Peak'leri -1 dB true peak altında tutar ve ne yaptığını söyler, örneğin `Mastered: -16 LUFS -> -14 LUFS, true peak -1.2 dBTP`.

## İlgili sayfalar

- [Mixer](/wiki/mixer/)
- [Dışa aktarma](/wiki/exporting/)
- [Mixing basics](/learn/mixing-basics/)
