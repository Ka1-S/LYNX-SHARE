---
source: cf4365cd92
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
İki LYNX SHARE ekstrası uygulamayı fare ve klavye olmadan çalınabilir kılar. İkisi de siz açana kadar kapalıdır ve ikisi de hiçbir bedeli olmadan yok sayılabilir.

## Dokunmatik ekran

Touch mode, dokunmatik ekranlı dizüstü bilgisayarlar ve tabletler için yapılmıştır. Fare eskisi gibi çalışmaya devam eder.

1. LYNX SHARE bir parmağı ilk kez gördüğünde `Dokunmatik modu aç` önerir. Basit iş akışında `Görünüm › Dokunmatik mod` ya da `Seçenekler › LYNX ekstraları...` içindeki anahtarı da kullanabilirsiniz.
2. Parmaklarınızı kullanın.

| Hareket | Ne yapar |
|---|---|
| Dokunma | Bir tıklama |
| Sürükleme | Bir fare sürüklemesi. Parmak yaklaşık 10 piksele kadar hareket edebilir ve yine de dokunma sayılır |
| Uzun basma (yaklaşık yarım saniye) | O noktada bir sağ tık: parmağınızın altındakinin menüsü. Her düzende çalışır |
| Bir knob üzerinde uzun basma | `-` ve `+` düğmeli bir değer penceresi açar |
| Birlikte hareket eden iki parmak | Zaman çizelgesini ve editörü kaydırır |
| Çimdikleme (pinch) | Zaman çizelgesini ve editörü yakınlaştırır |

[Basit iş akışında](/wiki/simple-layout/) Touch mode ayrıca kontrolleri parmak boyutuna getirir (`Görünüm` menüsündeki `Büyük denetimler (dokunmatik boyut)` ile aynı). İki parmakla kaydırma ve pinch yalnızca Basit iş akışında çalışır. Diğer düzenlerde dokunma, sürükleme ve uzun basma elde edersiniz.

Parmakla nota çalmak için [MIDI kontrolcüleri](/wiki/midi-controllers/) sayfasındaki dokunmatik klavyeye bakın.

## Oyun kumandası

Bir oyun kumandası transport'u çalar ve her kontrole bağlanabilir. Windows ve Linux'ta Xbox tarzı kumandalarla çalışır. macOS'ta işaretlediğinizde `Oyun kumandaları bu sistemde henüz desteklenmiyor. Bunun yerine bir MIDI denetleyici kullanın.` görünür.

1. Kumandayı takın.
2. `Seçenekler › MIDI ayarları...` (`F10`) seçeneğini açın ve `Oyun kumandası kullan` kutusunu işaretleyin.
3. LYNX SHARE `Oyun kumandası bağlandı` gösterir. Çıkardığınızda `Oyun kumandasının bağlantısı kesildi` gösterir.

### Varsayılan eşleme

| Kontrol | Ne yapar |
|---|---|
| `A` | Play / stop |
| `B` | Kayıt |
| `X` | Undo |
| `Y` | Metronom |
| D-pad yukarı / aşağı | Önceki track / sonraki track |
| D-pad sol / sağ | Bir ölçü geri / bir ölçü ileri |
| `LB` / `RB` | Önceki pattern / sonraki pattern |
| `Başlangıç` | Export penceresi |
| `Geri` (basılı tutun) | Tüm eşlemenin bir resmini gösterir |
| `LT` / `RT` | Basılı tutulurken seçili track'in ses seviyesini azaltır / artırır, tam basışta saniyede 12 dB |
| Sol stick, sol ve sağ | Seçili track'in pan'ı |
| Sağ stick | Serbest: onu herhangi bir knob'a bağlayın |

### Bir düğmeyi veya stick'i bir kontrole bağlamak

Her düğme ve stick ayrıca 16. kanalda bir MIDI controller gönderir. Düğmeler basılınca 127, bırakılınca 0 gönderir. Stick'ler ve tetikler 0 ile 127 arası gönderir, stick'lerin merkezi 64'tür.

1. Bir knob'a sağ tıklayın ve `Hızlı bağlantı: kontrolcüde bir knob oynatın (LYNX)` seçin.
2. Kumandada stick'i hareket ettirin veya düğmeye basın.

Bağlantı, diğer her [MIDI controller bağlantısı](/wiki/midi-controllers/) gibi çalışır. Kullanılan controller'lar 14 düğme için 102 ile 115, tetikler için 20 ve 21, stick eksenleri için 116 ile 119'dur.

## İlgili sayfalar

- [Basit iş akışı](/wiki/simple-layout/)
- [MIDI kontrolcüleri](/wiki/midi-controllers/)
- [Ayarlar](/wiki/settings/)
