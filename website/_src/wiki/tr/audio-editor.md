---
source: 70af28b5b5
review: machine-translated, native review due in 0.1.36 (round 190yq)
---
Audio editor, tek bir sesi dalga formu veya spektrogram olarak gösterir. Özellikleri FL Studio'nun Edison'ını izler. Bir bölüm seçer, düzenler ve sonucu [Playlist](/wiki/playlist/)'e veya bir Sampler kanalına gönderirsiniz. Düzenlemeleriniz siz gönderene veya kaydedene kadar editörde kalır.

## Nasıl açılır

| Nereden | Ne açılır |
|---|---|
| `Görünüm › Ses editörü` | Seçili Sampler kanalının sample'ı; sample kanalı seçili değilse boş bir editör. Varsayılan tuşu yoktur; [Shortcuts](/wiki/shortcuts/) yöneticisinde bir tane atayın (`Ses editörünü aç`) |
| `Düzen › Ses editörü...` | Kayıt almak veya dosya açmak için boş bir editör |
| Channel Rack, bir Sampler kanalının adına sağ tık › `Sample'ı ses editöründe düzenle...` | O kanalın sample'ı |
| Sampler sayfası, dalga formuna sağ tık › `Ses editöründe düzenle` | O kanalın sample'ı. Bkz. [Channel settings](/wiki/channel-settings/) |
| Playlist, bir ses klibinin menüsü › `Örneği düzenle` | Klibin sample'ı |
| Browser, bir sample'ın menüsü › `Ses editöründe düzenle...` | O dosya |
| Mixer, bir insert'in menüsü › `Ses editörü (bu insert'i kaydet)...` | O insert'i kaydedecek şekilde ayarlı bir editör |
| Kayıt düğmesinin menüsü › `Ses editörüne kaydet...` | Boş bir editör |

Klip başlatma iş akışında, bir ses klibinin Clip View'undaki `Düzen` düğmesi sample'ı editör penceresinde açar.

## Seçim

1. Bir bölümü seçmek için dalga formu üzerinde sürükleyin.
2. `Shift`+tıklama, seçimin yakın kenarını tıklanan yere taşır.
3. `Ctrl`+tıklama, seçim yapmadan imleci yerleştirir.
4. Çift tıklama, farenin altındaki bölgeyi seçer. Orada bölge yoksa çevresindeki işaretçiler arasındaki kesiti veya her şeyi seçer.
5. `Ctrl+A` her şeyi seçer. `Esc` seçimi kaldırır.

Araçlar seçim üzerinde, hiçbir şey seçili değilse sesin tamamı üzerinde çalışır. `Kes`, `Delete`, `Kırp` ve `Sessizlik` için seçim gerekir.

Tekerlek fare çevresinde yakınlaştırır, `Shift`+tekerlek kaydırır. `Görünüm › Tekerlek kaydırır (LYNX)` bunu değiştirir: tekerlek kaydırır, `Ctrl`+tekerlek yakınlaştırır.

## Edit menüsü

Editörün menü düğmesinde `Dosya`, `Format`, `Düzen`, `Seç`, `Araçlar`, `Bölgeler`, `Görünüm`, `Snap` ve `Kayıt` bulunur. Edit öğelerinin çoğu için dalga formuna sağ tıklayın.

| Öğe | Ne yapar |
|---|---|
| `Kes`, `Kopyala` | Seçimi keser veya kopyalar |
| `Araya yapıştır` | Panoyu imlecin olduğu yere ekler |
| `Üzerine yapıştır` | Seçimi panodaki içerikle değiştirir |
| `Karıştırarak yapıştır` | Panoyu sese karıştırır |
| `Stretch'le yapıştır` | Panoyu seçimin uzunluğuna sığdırır |
| `Delete` | Seçimi siler |
| `Temizle (sessizlik)` | Seçimi sessiz yapar |
| `Kırp (seçimi tut)` | Yalnızca seçimi tutar (`Ctrl+Del`, Edison'daki gibi) |
| `Sessizlik ekle...` | İmlecin olduğu yere sessizlik ekler (`Ins`, Edison'daki gibi) |
| `Tıklamasız (yumuşak) düzenleme` | Kesme, silme, kırpma, yapıştırma ve sessizleştirmeyi kenarlarında tıkırtı olmadan yapar |

Menüde ayrıca `Karıştırarak yapıştır (envelope)`, `Karıştırarak yapıştır (spektral)...`, `Değiştirerek yapıştır (davul)`, `Seçimi yeni bir Sampler kanalına gönder` ve `Döngüden sonraki bölümü sil` bulunur.

## Araçlar ve araç çubuğu

`Araçlar` menüsü `Envelope`, `Amp`, `Dalga formu`, `Zaman`, `Kanallar`, `Sentez`, `Betikler`, `Gürültü gate'i`, `Spektral`, `Bölgeler` ve `Analiz` olarak gruplanmıştır. Diğerlerinin yanı sıra `Amp...`, `Normalize et`, `Fade-in`, `Fade-out`, `Fade eğrisi`, `Ters`, `Time stretch / pitch shift...`, `Yeniden örnekle...`, `Temizle (denoise)...`, `Eşitle (EQ)...`, `Konvolüsyon reverb...` ve `MIDI'ye dönüştür` bulunur.

Araç çubuğunda yaygın düzenlemeler için düğmeler vardır: `Kes`, `Kopyala`, `Yapıştır`, `Delete`, `Kırp`, `Sessizlik`, `Fade-in`, `Fade-out`, fade eğrisi, `Normalize et`, `Amp...`, `Ters`, `Ters çevir`, `Orta`, `Stretch...`, `Yeniden örnekle...`, `İşaretçi`, `Bölge` ve `Döngü ayarla`.

Ayarları olan bir araç, `Sıfırla`, `Önizleme`, `Kabul et` ve `İptal` içeren kendi penceresini açar. `Kabul et` tek bir geri alma adımı oluşturur.

## Geri alma

Editörün projeninkinden ayrı, kendi geri alma listesi vardır. `Ctrl+Z` editörün adımlarını geri alır, `Ctrl+Y` yineler. `Geri alma geçmişi` düğmesi bunları listeler.

Göndermediğiniz düzenlemeler varken bir editörü kapattığınızda önce sorar: `Kanala gönder` (veya `Farklı kaydet...`), `Kaydetme` ya da `İptal`.

## Sonucu gönderme

`Gönder` düğmesinde şunlar bulunur:

| Öğe | Ne yapar |
|---|---|
| `Playlist'e ses klibi olarak gönder` | Sesi Playlist'e koyar |
| `Seçili kanala gönder` | Sesi seçili Sampler kanalına verir |
| `Yeni bir Sampler kanalına gönder` | Sesle yeni bir kanal oluşturur |
| `Seçimi yeni bir Sampler kanalına gönder` | Aynısı, yalnızca seçimle |
| `Replace the sample of "..."` | Sesi geldiği kanala geri verir |

`Dosya › WAV olarak kaydet` onu 16 bit, 24 bit veya 32 bit float dosya olarak kaydeder. Sürükleme düğmesi seçimi veya sesin tamamını Playlist'e ya da Channel Rack'e sürükler.

## Dosya bırakma

[Browser](/wiki/browser/)'dan veya sisteminizden bir ses dosyasını editörün üzerine bırakın. Dosyayı dalga formunun üzerinde tuttuğunuz sürece dalga formu çerçevelenir ve bırakmanın ne yapacağını söyler.

- Boş bir editör dosyayı açar.
- Ses varsa dosya onun yerine geçer. Bu tek bir geri alma adımıdır, yani `Ctrl+Z` eski sesi geri getirir.
- Bunun yerine dosyayı imlecin olduğu yere eklemek için bırakırken `Ctrl` tuşunu basılı tutun.

## Tuşlar

Bunlar editör odaktayken çalışır.

| Tuş | Ne yapar |
|---|---|
| `Space` | Çalar veya durdurur |
| `R` | Kayıt |
| `Del` | Seçimi siler |
| `Ctrl+Del` | Trim: yalnızca seçimi tutar |
| `Ins` | İmlecin olduğu yere sessizlik ekler |
| `Ctrl+X` / `Ctrl+C` / `Ctrl+V` | Kes, kopyala, yapıştır |
| `Ctrl+Z` / `Ctrl+Y` | Geri al, yinele |
| `Ctrl+S` | WAV olarak kaydet |
| `Home` / `End` | İmleç başa veya sona |
| `M` | İmlecin olduğu yere işaretçi ekler |
| `L` | Çalmayı döngüye alır |
| `S` | Dalga formu veya spektrogram |
| `E` | Farenin neyi düzenlediği: dalga formu veya bir envelope |
| `C` | Tıkırtısız düzenlemeyi açar veya kapatır |
| `F` | Tamamen uzaklaştırır |
| `+` / `-` | Yakınlaştırır veya uzaklaştırır |
| `1` - `5` | Snap modu |
| `F2` | Sample özellikleri |

## İlgili sayfalar

- [Recording](/wiki/recording/)
- [Channel settings](/wiki/channel-settings/)
- [Playlist](/wiki/playlist/)
- [Undo history](/wiki/undo-history/)
