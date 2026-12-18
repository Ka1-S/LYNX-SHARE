---
source: db58a76a31
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Sync, iki makineyi aynı tempoda ve şarkıda aynı yerde tutar. LYNX SHARE lider (gönderen) ya da takipçi (clock alan) olabilir. İkisi de MIDI sayfasındadır: `Seçenekler › MIDI ayarları...` veya `F10`.

## Lider olmak: sync göndermek

1. `Çıkış aygıtları` altında aygıtınızı bulun. Yoksa `Aygıt listesini yenile` düğmesine tıklayın.
2. `Master senkron gönder` kutusunu işaretleyin.
3. Yanındaki kutuda ne gönderileceğini seçin:

| Seçenek | Ne gönderir |
|---|---|
| `MIDI clock` | Çeyrek nota başına 24 darbe; Start, Continue, Stop ve Song Position Pointer ile. Davul makineleri, sequencer'lar ve modüler cihazlar için en iyisi |
| `MTC 24 fps`, `MTC 25 fps` | Film veya PAL hızında MIDI Time Code |
| `MTC 30 fps (non-drop)`, `MTC 30 fps (drop)` | Saniyede 30 kare MTC |
| `MTC 29.97 fps (non-drop)`, `MTC 29.97 fps (drop)` | NTSC hızında MTC |

MTC, şarkının zamanını çeyrek kareler olarak gönderir; konum sıçradığında ayrıca tam bir kare gönderir. Teyp tarzı kaydediciler ve video yazılımıyla kullanın. Bir tempoya göre çalışan her şey için `MIDI clock` kullanın.

4. Play'e basın. Diğer aygıt LYNX SHARE ile birlikte başlar.

`Ofset (ms)` sync'i -1000 ile 1000 ms arasında kaydırır. Pozitif bir değer onu daha geç, negatif bir değer daha erken gönderir. Cihaz geride kaldığında kullanın. Her çıkışın kendi offset'i vardır.

`All notes off gönder`, LYNX SHARE başladığında ve bir export'tan sonra aygıta all-notes-off mesajı gönderir. `Aktarımda plugin'leri sıfırla` açıkken yeni bir yere atladığınızda, hiçbir nota takılı kalmasın diye her MIDI kanalında da all notes off gönderir (CC 123).

## Takipçi olmak: harici clock

`Harici senkron` altında, `Harici clock senkronu` içinde bir giriş seçin. Giriş sizin için `Giriş aygıtları` altında açılır.

LYNX SHARE bundan sonra clock'un tempo, Start, Continue, Stop ve Song Position Pointer bilgilerini izler. Her küçük zamanlama dalgalanmasında sıçramasın diye tempoyu birkaç vuruş üzerinden ortalar ve 0,1 BPM altındaki değişiklikleri yok sayar. Vuruştan uzaklaşırsa küçük bir hız değişikliğiyle geri çeker. Büyük bir boşluk onu doğru yere atlatır.

`Harici senkron ofseti (milisaniye)` pozitif değerle LYNX SHARE'i daha geç, negatif değerle daha erken çalar. Aşağıdaki satır durumu gösterir: `Clock yok`, `Hazır, clock yok`, `Receiving clock ... BPM`, `Running: beat ..., ... BPM` veya `Clock çok hızlı!`.

## Bilmekte fayda var

- MIDI clock gelmediğinde LYNX SHARE aynı girişteki MIDI Time Code'u da izler: zaman kodunun konumundan başlar, projenin kendi temposunda çalar (MTC tempo taşımaz), iki kare içinde kalır ve zaman kodu durunca durur. Alttaki satır o zaman "MIDI Time Code izleniyor" ve konumu gösterir.
- Clock tarafından belirlenen bir tempo ses kliplerini yeniden boyutlandırmaz. Sesin uyması gerekiyorsa son tempoyu projede ayarlayın.
- Sync gönderip aynı anda bir donanım synth'ine nota da çalabilirsiniz. Bkz. [Donanım synth'i çalmak](/wiki/hardware-synth/).

## İlgili sayfalar

- [MIDI kontrolcüleri](/wiki/midi-controllers/)
- [Donanım synth'i çalmak](/wiki/hardware-synth/)
- [Ses ayarı](/wiki/audio-setup/)
