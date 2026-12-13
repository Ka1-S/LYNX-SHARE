---
source: 55d17b6da5
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Remote API; betikler, editörler ve diğer programlar için küçük bir yerel arayüzdür. Onunla bilgisayarınızdaki bir program açık projeyi okuyabilir, çalıp durdurabilir, tempoyu değiştirebilir ve pattern'leri, kanalları, plugin'leri ve Playlist'i düzenleyebilir. Kendi araçlarını yazan kişiler için tasarlanmıştır. Müzik yapmak için ona ihtiyacınız yok.

Varsayılan olarak kapalıdır ve bir knob'u bir MIDI kontrolcüye bağlayan [kontrolcü bağlantılarıyla](/wiki/midi-controllers/) aynı şey değildir.

## Açmak

1. `Seçenekler › Genel ayarlar...` yolunu açın.
2. `Uzaktan kontrol` bölümünde `Bu bilgisayardaki diğer uygulamaların LYNX'i kontrol etmesine izin ver (Uzak API)` kutusunu işaretleyin.
3. Altındaki satır `Uzaktan kontrol etkin — yerel istemciler bu projeyi okuyabilir ve düzenleyebilir.` der.

Durdurmak için kutunun işaretini kaldırın. Dinleyici o zaman kapanır ve programların onu bulmasını sağlayan dosya silinir. LYNX SHARE'i sizin için başlatan bir program bunun yerine `LYNX_CONTROL_ENABLED=1` ayarlayabilir.

## Neden güvenli

- Yalnızca `127.0.0.1` üzerinde, yani kendi bilgisayarınızda dinler. Ağdaki hiçbir şey ona ulaşamaz. Bkz. [Gizlilik ve çevrimdışı mod](/wiki/privacy-offline/).
- Bir program, LYNX SHARE'in dinleyici her başladığında ayarlar klasöründeki özel bir dosyaya (`control/connection.json`) yazdığı bir sırrı bildiğini kanıtlamalıdır. Bu dosyayı yalnızca kendi kullanıcınız okuyabilir. Ona bir parola gibi davranın: onu asla bir sohbete ya da prompt'a yapıştırmayın.
- Projeyi düzenleyen bir program hangi projeyi ve hangi revizyonu okuduğunu söylemelidir. Bu arada bir şeyi değiştirdiyseniz düzenleme `changed` koduyla reddedilir ve hiçbir şey yazılmaz.
- Siz kayıt yaparken ya da bir kontrolü fareyle tutarken değişiklikler reddedilir. Pattern'lerin, kanalların, plugin'lerin ve Playlist'in çoğu düzenlemesi için ayrıca çalmanın durmuş olması gerekir.
- Kabul edilen her düzenleme [geri alma geçmişinde](/wiki/undo-history/) bir adımdır, böylece geri alabilirsiniz.

## Geliştiriciler için

Tam açıklama [docs/REMOTE_CONTROL.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/docs/REMOTE_CONTROL.md) içindedir: el sıkışma, her işlem, sınırlar ve hata kodları. Kaynaktaki `examples/remote_control.py`, yalnızca Python standart kütüphanesini kullanan bir istemcidir. Varsayılan olarak yalnızca durumu okur.

## İlgili sayfalar

- [MIDI kontrolcüleri](/wiki/midi-controllers/)
- [Ayarlar](/wiki/settings/)
- [Komut satırı](/wiki/command-line/)
