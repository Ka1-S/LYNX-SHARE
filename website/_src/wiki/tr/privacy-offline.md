---
source: 6efa5a9d61
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
LYNX SHARE'de telemetri, analitik, reklam, hesap ve lisans denetimi yoktur. Hemen her şey bilgisayarınızda kalır. Bu sayfa, bağlandığı birkaç durumu ve hepsini nasıl durduracağınızı listeler. Tam politika [PRIVACY.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/PRIVACY.md) dosyasındadır.

## LYNX SHARE neyle bağlantı kurar

| Ne | Nereye | Ne zaman | Nasıl kapatılır |
|---|---|---|---|
| Güncelleme denetimi | GitHub'ın herkese açık sürüm listesi | Açılıştan birkaç saniye sonra, en fazla üç saatte bir ve yalnızca karşılama kartında açık bıraktıysanız | `Seçenekler › Genel ayarlar...`, `Güncellemeleri otomatik denetle` işaretini kaldırın |
| Güncelleme indirme, `Go back to...` | Projenin GitHub'daki sürümleri | Yalnızca tıkladığınızda | Tıklamayın |
| Çökme raporu | `lynx-share.com` | Yalnızca `Gönder` düğmesine tıkladığınızda ya da `Her zaman gönder` seçtiğinizde | `Seçenekler › Genel ayarlar...`, `Çökme raporları`, `Asla gönderme` |
| Stem modeli | Hugging Face | Bir kez, yalnızca `Sample'dan stem'leri çıkar` seçip indirmeyi kabul ettikten sonra. Sesiniz yüklenmez | Kabul etmeyin |
| Canlı oturum | `relay.lynx-share.com` | Yalnızca bir canlı oturumdayken. Uçtan uca şifrelidir ve relay onu okuyamaz | Oturumdan çıkın |

Bir paket (`Projeyi gönder...`, `Bir partiyi birleştir...`) bir dosyadır ve ağ kullanmaz. `Uzaktan kontrol` seçeneği yalnızca kendi bilgisayarınızda (`127.0.0.1`) dinler; plugin taraması ve sandbox yereldir.

`Yardım` menüsündeki, Destek penceresindeki, `Proje bilgisi` içindeki bağlantılar ve çeviri bağlantısı, yalnızca tıkladığınızda web tarayıcınızı açar. Bağlantıyı o zaman LYNX SHARE değil, tarayıcı kurar.

Üçüncü taraf plugin'ler başka programlardır. Lisansları denetleyebilir ya da preset mağazalarını kendiliğinden açabilirler, taranırken de. LYNX SHARE bunu içeriden durduramaz.

## Çevrimdışı çalıştırmak

Ağı olmayan bir bilgisayar ya da bir paketleyicinin sandbox'ı için çevrimdışı modu ayarlayın. Ayarlar ne derse desin açık kalır.

- `LYNX_OFFLINE=1` ortam değişkenini ayarlayın (`true`, `yes` ve `açık` da çalışır) ya da
- programı `--offline` ile başlatın, örneğin `LYNX.exe --offline`.

O zaman LYNX SHARE kendi başına hiçbir ağ bağlantısı açmaz:

- güncelleme denetimi çalışmaz ve `Güncelle` ile `Go back to...` programın çevrimdışı olduğunu söyler;
- `Canlı oturum başlat...` ve `Canlı oturuma katıl...` bir notla gri olur;
- çökme raporu asla gönderilmez. Ayarlar klasöründe bekler ve mod kapalıyken ve kabul ederseniz sonra gider;
- stem modeli indirilmez. Zaten kuruluysa her zamanki gibi çalışır. Çevrimdışı kullanmak için dosyayı modeller klasörüne kopyalayın.

`Projeyi gönder...` ve `Bir partiyi birleştir...` yine çalışır. Mod hiçbir ayarı değiştirmez: değişken olmadan aynı kurulum eskisi gibi davranır. Ayarlarda bunun için bir anahtar yoktur. LYNX SHARE onu sizin için başlatmaz ya da durdurmaz.

Mod olmadan da LYNX SHARE ağ olmadan başlar ve tam çalışır. Açılışta hiçbir şey onu beklemez ve başarısız bir güncelleme denetimi sessizdir.

## İlgili sayfalar

- [Güncellemeler, kanallar ve geri dönme](/wiki/updates/)
- [Online oturumlar](/wiki/online-sessions/)
- [Komut satırı](/wiki/command-line/)
- [Projeyi destekleyin](/wiki/support/)
