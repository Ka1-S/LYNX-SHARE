---
source: b10a71b4f9
review: machine-translated, native review due in 0.1.36 (round 193a)
---
Her MIDI klavye ve pad kontrolcüsü LYNX SHARE ile çalışır. Bazıları kendini ayarlar. Diğerleri düğme başına birkaç tıklama ister.

## 1. Açın

1. Kontrolcüyü takın ve `Seçenekler › MIDI ayarları...` (`F10`) sayfasını açın.
2. `Giriş aygıtları` altında işaretleyin. Listede yoksa `Aygıt listesini yenile` düğmesine tıklayın.
3. Bir tuşa basın. [Channel Rack](/wiki/channel-rack/) içinde seçili olan kanal ses verir.

Bir kontrolcü çoğu zaman iki veya daha fazla port gösterir. İlki genellikle tuşları ve pad'leri taşır. Adında çoğu zaman `DAW`, `MCU` veya `MIDIIN2` geçen ikincisi taşıma düğmelerini, fader'ları ve ışıkları taşır. İkisini de işaretleyin.

## 2. Kendini ayarlayıp ayarlamadığına bakın

Her portun yanındaki `Kontrolcü türü` alanına bakın.

- Parantez içinde bir profil adı: düğmeler, fader'lar, döner düğmeler, pad'ler ve ışıklar ayarlanmıştır. 5. adıma geçin.
- `Genel denetleyici`: kontrolcünüz nota çalar. Diğer kontrollerini 3. ve 4. adımlardaki gibi bağlayın.

Bunların bir profili var. Çoğu ikinci bir port üzerinden çalışır, bazıları da cihazda bir ayar ister.

| Kontrolcü | Önce ne yapmalı |
|---|---|
| Arturia MiniLab 3 | `MiniLab 3 MCU` portunu açın |
| Arturia KeyLab Essential mk3 | Arturia'nın MIDI Control Center programında DAW modunu Mackie Control yapın ve `MCU/HUI` portunu açın |
| Novation Launchkey MK3 | İkinci portunu işaretleyin (`DAW`) |
| Akai APC Key 25 mk2 | İkinci portunu işaretleyin |
| Akai Fire | Hiçbir şey. Adından tanınmazsa `Akai Fire` türünü elle seçin |
| Korg nanoKONTROL2 | Bir Mackie Control modunda başlatın, sonra türünü elle seçin |
| Mackie Control modu olan başka bir kontrolcü | O moda geçirin. Adından tanınmazsa `Mackie Control Universal` türünü elle seçin |

Profiller üreticilerin belgelerinden yazıldı. Henüz gerçek bir cihazda denenmediler, bu yüzden sizinkinin nasıl çalıştığını lütfen [bize bildirin](https://github.com/Ka1-S/LYNX-SHARE/issues).

Akai MPK mini için henüz profil yok. Onu 3. ve 4. adımlardaki gibi bağlayın.

## 3. Bir düğmeyi veya fader'ı bağlayın

1. LYNX SHARE'de düğmeye veya fader'a sağ tıklayın.
2. `Hızlı bağlantı: kontrolcüde bir knob oynatın (LYNX)` öğesini seçin.
3. Kontrolcünüzdeki düğmeyi veya fader'ı oynatın. Artık bağlıdır ve bağlantı projeyle birlikte kaydedilir.

Bir enstrümanın düğmeleri için enstrümanı açın ve her düğmede aynısını yapın.

## 4. Çalma, durdurma, kayıt ve klipleri bağlayın

1. `Seçenekler › MIDI eşleme modu` öğesini seçin. [Klip başlatma iş akışında](/wiki/layouts/) `Ctrl+M` tuşlarına basın.
2. Eşlenebilen her şey renklenir. Çalma, durdurma veya kayıt düğmesine tıklayın. Klip başlatma iş akışında bir klibe, bir sahneye veya `Oturum Kaydı` düğmesine de tıklayabilirsiniz.
3. Kontrolcünüzdeki düğmeye veya pad'e basın.
4. `MIDI eşleme modu` modunu aynı yolla kapatın. Eşlemeler artık çalışır.

Klavyenizin taşıma düğmeleri MMC (MIDI Machine Control) gönderebiliyorsa klavyede bunu seçin; cihaz numarası 127 (tümü) veya 0 olsun. Çalma, durdurma ve kayıt o zaman hiçbir şey bağlamadan çalışır, geri ve ileri sarma bir ölçü ilerler. Hem MMC hem de eşlenmiş nota olarak gelen bir basış bir kez sayılır. Bunun anahtarı MIDI ayarlarındaki `MMC düğmeleriyle çalma, durdurma ve kayıt (LYNX)` seçeneğidir ve varsayılan olarak açıktır.

## 5. Klipleri pad'lerden çalın

Klip ızgarasını görmek için `Görünüm › Düzen › Klip başlatma (Ableton Live)` öğesini seçin. Akai APC Key 25 mk2, Akai Fire veya Novation Launchkey MK3 ile pad'ler ızgaranın bir bölümünü gösterir. Başka bir kontrolcüde istediğiniz pad'leri 4. adımdaki gibi eşleyin.

| | Akai APC Key 25 mk2 | Novation Launchkey MK3 |
|---|---|---|
| Pad'leri step'lerden kliplere geçirmek | Shift + Play | Device Lock |
| Bir klip çalmak veya kayda hazır bir izin boş yuvasına kaydetmek | Klibin pad'i | Klibin pad'i |
| Bir sahne çalmak | Scene Launch, satır başına bir düğme | `>` düğmesi üst satırı çalar |
| Durdurmak | Bir iz düğmesi veya Stop All Clips | Stop / Solo / Mute tüm klipleri durdurur |
| Başka izlere ve sahnelere geçmek | Shift + 1 ile 4 arasındaki iz düğmeleri | İz ve sahne düğmeleri |

Yanan bir pad'de klip vardır. Klip çalarken yeşil olur, klip sırasını beklerken yanıp söner, kayıt yaparken kırmızıdır.

## 6. Akai Fire kullanmak

Dört mod düğmesi, 64 pad'in ne yapacağını seçer.

| Mod | Pad'ler |
|---|---|
| STEP | Bir satır bir kanal, bir pad bir adımdır. Koymak için basın, kaldırmak için yeniden basın |
| NOTE | Seçili kanalı piyano tuşları gibi ya da satır başına bir dörtlü aralıkla çalar. Değiştirmek için SELECT'e basın, sonra çevirin |
| DRUM | FPC'nin pad'lerini, bir slicer'ın dilimlerini ya da SELECT'e bastıktan sonra kanal başına bir pad çalar |
| PERFORM | Ekrandaki klipleri çalar: klip başlatma yerleşimindeki klip ızgarasını ya da performans modundaki Playlist'i |

- Satırlar arasında gezinmek için SELECT'i çevirin. GRID düğmeleri adımlar, oktavlar ya da klipler arasında gezinir.
- Bir adımın pad'ini basılı tutup bir düğmeyi çevirerek o adımı değiştirin: velocity, panorama, Mod X ya da Mod Y. Pad'i tutarken de SELECT satırları kaydırır.
- Çevirmeli düğmelerin yanındaki tuş neyi kontrol edeceklerini seçer: kanal, mikser kanalı ya da enstrüman. User 1 enstrümanın 1-4 arası kontrolleri, User 2 5-8 arası kontrolleridir. Elle bağladığınız bir düğme dört durumda da sizin bağlantınızı izler.
- Ekranda klip yoksa PERFORM pad'leri sönük kalır.

Akai, Fire için bir MIDI haritası yayımlamıyor, bu yüzden profili [SEGGER'in açıklamasını](https://blog.segger.com/decoding-the-akai-fire-part-1/) izler. O da henüz gerçek bir cihazda denenmedi. Küçük ekran şimdilik kullanılmıyor.

## Hiçbir şey olmazsa

- Windows'ta birçok kontrolcüyü aynı anda yalnızca bir program kullanabilir. Diğer müzik programlarını ve üreticinin uygulamasını kapatın, sonra `Aygıt listesini yenile` düğmesine tıklayın.
- Işıklar yanmıyor: `Kontrolcü türü` yanındaki satırı okuyun. Işıkların gönderildiği portu söyler.
- Bir profilin düğmesi veya fader'ı önce hiçbir şey yapmaz: hiçbir şey sıçramasın diye ekrandaki değere ulaşınca devralır. Elle bağladığınız düğme değeri hemen değiştirir. Onun da beklemesi için MIDI ayarlarında `Pickup (devralma modu)` seçeneğini açın.

Sizinkinde bir sorun mu var? Lütfen [bize bildirin](https://github.com/Ka1-S/LYNX-SHARE/issues).

## İlgili sayfalar

- [MIDI kontrolcüleri](/wiki/midi-controllers/)
- [Yerleşimler](/wiki/layouts/)
- [Kayıt](/wiki/recording/)
- [Donanım synth çalma](/wiki/hardware-synth/)
