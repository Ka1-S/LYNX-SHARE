---
source: 0bccef2fdb
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Bir `MIDI Out` kanalı kendisi ses üretmez. Bilgisayara taktığınız bir klavyeye, synth modülüne veya davul makinesine MIDI gönderir. LYNX SHARE notaları duyacağınız anda gönderir, böylece donanım şarkının geri kalanıyla uyumlu kalır.

## Kurulum

1. Synth'i bağlayın. `Seçenekler › MIDI ayarları...` (`F10`) seçeneğini açın. `Çıkış aygıtları` altında aygıtınız listelenmelidir. Listelenmediyse `Aygıt listesini yenile` düğmesine tıklayın. Hiçbir şey takılı değilse sayfa `MIDI çıkış aygıtı bulunamadı.` der.
2. Aygıta bir `Port` numarası verin, örneğin 1. Numara yalnızca kanalları aygıtlara bağlayan bir addır.
3. [Channel rack](/wiki/channel-rack/)'te `+ kanal ekle` kutusuna tıklayın ve `MIDI Out` ekleyin. Enstrüman menüsünde `MIDI` altındadır.
4. Kanalı açın. `Port` değerini aynı numaraya ayarlayın ve synth'inizin dinlediği MIDI kanalını seçin (1 ile 16).
5. Kanal için notaları [Piano roll](/wiki/piano-roll/)'da yazın ya da çalın. Synth onları çalar.

Bir portta birkaç aygıt olabilir ve bir aygıt birkaç kanal tarafından çalınabilir. MIDI giriş portu aynı numara olan plugin'ler de kanalı çalar.

## Kanalın gönderdikleri

Pencere, 8 sayfada 72 kontrol gösterir, sayfa başına 9 knob.

| Öğe | Ne yapar |
|---|---|
| Notes | Note on ve note off. `Nota rengini MIDI kanalına eşle` her notayı rengine ait kanalda gönderir |
| Patch ve `Bank MSB / LSB` | Program change; isteğe bağlı olarak önce bir bank select ile |
| Controls | Her knob bir controller (CC), RPN, NRPN, kanal aftertouch'ı veya bir nota gönderir. `Tür`, `Kontrolcü`, `Aralık` ve `Kanal geçersiz kılma` ayarlamak için bir knob'a sağ tıklayıp `Yapılandır...` seçin |
| `Pan, ses düzeyi ve perde gönder` | Kanalın kendi pan, volume ve pitch değerleri CC 10, CC 7 ve pitch bend olarak çıkar |
| `Sıfırla` | All controllers off (CC 121) ve reset'in geri kalanını gönderir |
| `Tüm kontrol değerlerini şimdi gönder` | `Seçenekler` menüsünde. Her etkin kontrolün değerini yeniden gönderir |

Knob'lar, diğer her knob gibi otomasyon klipleri ve pattern olaylarıyla hareket eder. `Preset'ler`, bir kontrol setini FL Studio `.fst` preset'i olarak yükler ve kaydeder. Kendi preset'leriniz `Ön ayarlarım` altındadır.

## Zamanlama

LYNX SHARE her notayı ne zaman duyacağınızı hesaplar: bloğun başlangıcı, artı buffer, artı ses aygıtının çıkış gecikmesi, artı öncesindeki plugin'lerin gecikmesi. Mesajı o anda gönderir. Synth'inizin sesi de ses aygıtından çalınıyorsa ikisi birlikte kalır.

Çalmayı durdurduğunuzda basılı tutulan notalar bitirilir, böylece hiçbir şey takılı kalmaz.

## Henüz çalışmayanlar

- SysEx mesajları donanım portlarına gönderilmez.
- Linux'ta bir mesaj birkaç milisaniye geç çıkabilir. [Ses ayarı](/wiki/audio-setup/) sayfasındaki gibi gerçek zamanlı öncelik ayarlandığında daha güvenilirdir.
- Bir synth'e MIDI gönderen ve sesini gecikme telafisiyle geri getiren birleşik bir enstrüman yoktur. Synth'in sesini bir girişe takıp bir Mixer insert'inde kullanın ya da bir [Hardware Insert](/wiki/hardware-outputs/) kullanın.
- Yol gerçek bir port olmadan, bir yedek ile test edildi. Aygıtınızla başarısız olursa bildirin.

Synth'in clock'unu da senkronlamak için bkz. [Donanımla senkronizasyon](/wiki/sync-with-hardware/).

## İlgili sayfalar

- [Donanımla senkronizasyon](/wiki/sync-with-hardware/)
- [MIDI kontrolcüleri](/wiki/midi-controllers/)
- [Channel rack](/wiki/channel-rack/)
- [Harici cihazlara gönderme](/wiki/hardware-outputs/)
