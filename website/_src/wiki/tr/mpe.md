---
source: 91be9d58ce
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
MPE (MIDI Polyphonic Expression), her notanın Seaboard, Linnstrument ya da Push 3'ün çaldığı gibi kendi bend'ine, slide'ına ve basıncına sahip olmasını sağlar. Bu bir LYNX SHARE eklemesidir: FL Studio'da MPE anahtarı yoktur. LYNX SHARE, MPE'yi Piano Roll'un zaten sahip olduğu nota özelliklerine eşler.

## Her hareket neye dönüşür

| Kontrolcüde | MIDI mesajı | Notanın özelliği | Nerede görürsünüz |
|---|---|---|---|
| Parmağı yana kaydırmak ya da tuşu bend etmek | Notanın kendi kanalında pitch bend | Cent cinsinden `İnce pitch` | Piano Roll'un şerit kutusu: `İnce pitch` |
| Parmağı yukarı aşağı kaydırmak (slide, timbre) | CC 74 | `Mod X` | Şerit kutusu: `Mod X` |
| Dokunduktan sonra daha sert basmak | Channel pressure | `Mod Y` | Şerit kutusu: `Mod Y` |

Ölçekler:

- Pitch bend: üye kanalın bend aralığı 48 yarım ses, yani MPE belirtiminin varsayılanıdır. İnce pitch -120 ile +120 cent tutar, bu yüzden geniş bir bend 1,2 yarım sesde kesilir.
- CC 74: orta değer (64) `Mod X` 0,5'tir, yani merkez. Daha düşük değerler 0'a doğru iner, daha yüksekler 1'e doğru çıkar.
- Basınç: basınç yoksa `Mod Y` 0,5'tir, tam basınç 1'dir. 0,5'in altındaki `Mod Y` basınç göndermez.

## Açmak

1. `Seçenekler › MIDI ayarları...` (`F10`) yolunu açın.
2. Aygıtı bulun. `Her MIDI kanalı` yazan ilk listede `MPE denetleyici` seçin (listenin sonunda).
3. Yanındaki kutuda üye kanalları seçin: `Kanal 2`'den `Channels 2-16`'ya kadar. MPE alt bölgesi MIDI kanal 1'i ana kanal olarak, 2'den yukarıdaki kanalları da her biri bir nota için kullanır.
4. Çalın. [Channel Rack](/wiki/channel-rack/)'te, değerleri izleyen bir enstrümanı olan bir kanal seçin.

Sampler ve LYNX SHARE'in dahili synth'i fine pitch, `Mod X` ve `Mod Y` değerlerini izler. Üçüncü taraf bir plugin, plugin penceresinin `Plugin seçenekleri` bölümünde `MIDI` altındaki `MPE` açıkken MPE alır. Her nota o zaman kendi MIDI kanalından, 2 ile 16 arasında çıkar; fine pitch o kanalın pitch bend'i, `Mod X` CC 74 ve `Mod Y` basınç olarak gider. VST3 nota başına tuning okuyan plugin'ler pitch'i bu yolla alır.

## Kayıt ve düzenleme

Kaydedilen notalar, nota başına bu üçünün her birinden tek bir değer tutar. [Piano Roll](/wiki/piano-roll/)'da normal notalar olarak görünürler ve şerit kutusu onları düzenler.

Klip başlatma iş akışının klip görünümünde `MPE` sekmesi her notanın eğrilerini gösterir. Nota başına ifadeli Live set'leri eğrileriyle açılır. Sekmede `Şeridi göster:` menüsünden seçilen `Slide`, `Basınç`, `Velocity` ve `Release velocity` şeritleri vardır. Bir şeritte nokta eklemek için çizgiye tıklayın, bir noktayı taşımak için sürükleyin ve silmek için çift tıklayın. `B` Draw Mode'dur: eğriyi çizmek için sürükleyin. Eğriler pitch bend, slide ve basıncı kapsar.

## Sınırlar

- Yalnızca alt bölge desteklenir.
- MPE yalnızca fine pitch, `Mod X` ve `Mod Y` değerlerine gider. Genel bir ses başına modülasyon yönlendirmesi değildir.
- Başka bir programın kaydedilmiş bir referansıyla karşılaştırılmadı ve LYNX SHARE'in kendi testlerinde gerçek bir MPE kontrolcüsüyle denenmedi.

## İlgili sayfalar

- [MIDI kontrolcüleri](/wiki/midi-controllers/)
- [Piano Roll](/wiki/piano-roll/)
- [Yerleşimler](/wiki/layouts/)
