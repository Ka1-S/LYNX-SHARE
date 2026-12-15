---
source: 8bdc0bcf95
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![Kayıt penceresi ne kaydedileceğini soruyor: ses, notalar ve otomasyon, her şey ya da ses editörüne ses](/assets/img/wiki/record-dialog.webp)

Aktarımdaki kayıt düğmesi ya da `R` tuşu kaydı açar. İlk seferde bir pencere ne kaydetmek istediğinizi sorar. Ses, [Playlist](/wiki/playlist/)'e ses klipleri olarak gider. Notalar geçerli pattern'e girer. Oynattığınız kontroller otomasyon olur.

## Mikrofon veya enstrüman kaydetmek

1. `Seçenekler › Ses ayarları...` yolunu açın ve bir giriş aygıtı seçin.
2. [Mixer](/wiki/mixer/)'ı (`F9`) açın ve boş bir insert seçin.
3. İnsert'in efekt yuvalarının üstündeki giriş kutusuna tıklayın ve bir giriş seçin. Stereo çiftler önce gelir, tekli kanallar `(mono)` ile işaretlidir.
4. Giriş kutusunun yanındaki kayda hazırlama düğmesine ya da insert'in şeridinin altındaki simge satırındaki noktaya tıklayın.
5. `R` tuşuna basın ve `Ses, Playlist'e ses klibi olarak` seçeneğini seçin.
6. Çalma kendiliğinden başlamadıysa çal'a basın ve performansınızı yapın.
7. Durdur'a basın. Kayıt, Playlist'te bir ses klibidir.

`Shift+R` 4'ten 6'ya kadar olan adımları tek tuşta yapar: seçili insert'i kayda hazırlar, yalnızca ses kaydeder ve çalmayı başlatır. Durdurmak için yeniden basın.

Kayda hazır bir insert'in girişe ihtiyacı yoktur. Girişi yoksa kendisine yönlendirilen sesi (sample'lar, enstrümanlar, diğer insert'ler) giriş kutusunun menüsünde seçilen konumda, varsayılan olarak `EQ'dan sonra`, kaydeder; böylece bir insert'i dinlerken bir klibe bounce edebilirsiniz. Girişi de varsa kayıt, FL Studio'daki gibi girişi ve yönlendirilen sesi birlikte içerir.

Bir insert için girişten fazlasını kaydeden bir giriş seçtiğinizde (ona gönderen diğer kanallar da kaydedilir), LYNX SHARE FL Studio'nun yaptığı gibi `Yalnızca harici giriş` olarak değiştirmek isteyip istemediğinizi sorar. O insert'te girişi tek başına kaydetmek için `Evet` yanıtını verin.

## Tek tıkla ses kaydı

`Araçlar › Tek tıkla ses kaydı` FL Studio'daki gibi bir kaydı tek adımda başlatır. Seçili mixer insert'i üzerinde çalışır. Master veya hiçbiri seçili değilse girişi olan ilk insert'i, o da yoksa boş bir insert'i alır.

| Komut | Ne yapar |
|---|---|
| `Edison ses düzenleyici/kaydediciye` | Edison'ı insert'e koyar, çalma başlayınca kaydedecek şekilde ayarlar ve çalmayı başlatır. Bkz. [Mixer](/wiki/mixer/) |
| `Ses klibi olarak Playlist'e` | Song moduna geçer, insert'i arm eder, girişi yoksa sorar ve kaydı ile çalmayı başlatır. Zaten arm edilmiş insert'ler olduğu gibi kaydeder |

## Kayıt penceresinin sunduğu seçenekler

| Seçenek | Ne yapar |
|---|---|
| `Ses, Playlist'e ses klibi olarak` | Seçili mixer insert'ini kayda hazırlar ve girişi yoksa girişini sorar |
| `Notalar ve otomasyon` | Bir MIDI klavyeden veya bilgisayar klavyesinden notaları ve oynattığınız kontrolleri kaydeder |
| `Her şey` | Notalar, otomasyon ve kayda hazır insert'lerden ses |
| `Ses, ses editörüne` | Şarkı çalarken girişi yeni bir ses editörüne kaydeder |

Seçiminizi saklamak için `Bir daha sorma` kutusunu işaretleyin. Bundan sonra kayıt filtresi için kayıt düğmesine sağ tıklayın: `Otomasyon`, `Notalar`, `Ses`, `Klipler` ve pencereyi geri getirmek için `Kayıt başlarken ne kaydedileceğini sor`.

## Bir insert'in giriş kutusu

![3. insert'i kayda hazır, giriş kutusu 1 ve 2 girişlerine ayarlı Mixer](/assets/img/wiki/mixer-input.webp)

| Ayar | Ne yapar |
|---|---|
| `Ses giriş kaynağı` | Bu insert'in çaldığı ve kaydettiği aygıt girişi ya da `(yok)` |
| `Kayıt` | Kaydın nereden alındığı: `Yalnızca harici giriş`, `Harici ve mixer girişi`, `Efektlerden sonra`, `EQ'dan sonra`, `Seviye ve pan'dan sonra` veya `Kanaldan sonra` |
| `Kuru girişi de ikinci kayıt olarak al (LYNX)` | İşlenmemiş girişi, işlenmiş bir kaydın yanında saklar |
| `Harici girişi dinle` | `Kapalı`, `Kayda hazırken`, `Otomatik (kayda hazırken, çalma sırasında değil)` veya `Açık` |
| `Record safe (can't be armed)` | Insert'i yanlışlıkla kayda hazırlanmaktan korur |

## Nota kaydetmek

Notalar bir MIDI klavyeden, bilgisayar klavyesinden (`Ctrl+T`) ya da dokunmatik klavyeden gelir ve geçerli pattern'de seçili kanallara gider. Bkz. [MIDI kontrolcüleri](/wiki/midi-controllers/).

- `Kaydedilen notaları harmanla` (`Ctrl+B`) overdub ile değiştirme arasında karar verir. Açıkken yeni notalar pattern'in notalarına katılır. Kapalıyken kaydedilen bir kanalın eski notaları temizlenir.
- `Kaydedilen notaları genel snap'e kuantize et` kayıt seçeneklerindedir.
- `Adım adım giriş` (`Ctrl+E`) durmuşken çalışır: çaldığınız her nota snap adımı kadar arayla, birbiri ardına pattern'e girer. FL Studio'da olduğu gibi `Numpad *` bir adım atlar (bir es) ve `Numpad /` bir adım geri gider. Bir notayı basılı tutup `Numpad *` tuşuna her bastığınızda nota bir adım uzar. Sustain pedalı da bir adım atlar. Bkz. [Adım adım giriş](/wiki/piano-roll/#step-edit-enter-notes-one-by-one).
- `MIDI yakala` (`Ctrl+Shift+Alt+R`), kayıt kapalı olsa bile az önce çaldığınız notaları pattern'e koyar. Bkz. [Az önce çaldığınızı yakalayın](#capture-what-you-just-played).
- Sustain pedalı (CC 64) ve sostenuto pedalı (CC 66) çaldığınız notaları tutar ve kaydedilen nota pedal kalkana kadar sürer. Bir Layer kanalı pedalı kanallarına iletir. `Seçenekler › MIDI ayarları...` içinde `Ayak pedalı nota bırakmayı yönetir` kapalıyken pedal bunun yerine plugin'lere bir kontrolcü olarak gider.
- Song modunda, pattern'inden uzun bir pattern klibine kaydedilen notalar çaldığınız yerde kalır ve pattern büyür. Kayıt, pattern'in ilk ölçülerinin üzerine geri katlanmaz. `Uzatılmış pattern klipleri pattern'lerini döngüye alır (LYNX)` açıkken yalnızca zaten nota olan ölçülerin üzerinde çalınan notalar döngüye girer.

Kayıt sırasında oynattığınız kontroller Song modunda otomasyon klipleri, Pattern modunda pattern olayları olarak yazılır. Bkz. [Otomasyon](/wiki/automation/).

## Kayıt seçenekleri

Seçenekler `Seçenekler › Kayıt` içinde ve kayıt düğmesinin sağ tık menüsündedir.

| Komut | Tuş | Ne yapar |
|---|---|---|
| `Geri sayım` | `Ctrl+P` | Kayıt başlamadan önce kapalı, 1 ölçü, 2 ölçü veya 4 ölçü metronom. `Ctrl+P` kapalı ile en son seçtiğiniz uzunluk arasında geçiş yapar. Seçim program kapatılınca korunur; yeni bir kurulum FL Studio'daki gibi 1 ölçü ile başlar |
| `Metronom` | `Ctrl+M` | Çalarken tık sesi |
| `Başlamak için ilk notayı bekle` | `Ctrl+I` | Kayıt siz çalana kadar bekler |
| `Döngülü kayıt` | yok | Kayıt devam etmek yerine döngüye girer |
| `Ses: döngü bölgesinde punch in/out` | yok | Döngü bölgesinden geçerek çalar ve yalnızca içindeki sesi tutar |
| `Ses: pre-roll` ve `post-roll` | yok | Punch-in'den önce ve punch-out'tan sonra çalınan kapalı, 1, 2 veya 4 ölçü |
| `Kayıt çalmayı başlatır` | yok | Kaydı açmak çal'a da basar |
| `Kayıt durunca insert'lerin kayıt hazırlığını kaldır` | yok | Her kayıttan sonra kayda hazır insert'ler serbest bırakılır |

`Kayıt sırasında düşük gecikme`, kayıt düğmesinin sağ tık menüsünde ve Mixer'ın insert menüsünde `Diske kayıt` altındadır. Varsayılan olarak kapalıdır. Girişi olan bir insert kayda hazırken veya izlemesi `Açık` iken, Master'a giden yolda gecikme ekleyen efektler devre dışı bırakılır. Bu yalnızca duyduğunuzu değiştirir: kayıt efektlerden sonra alınıyorsa, örneğin `Efektlerden sonra` ile, insert tüm efektlerini korur. İnsert'in kayda hazırlığı kaldırılınca efektler geri gelir.

`Kayıtları ses gecikmesine göre hizala` (FL Studio: Latency compensation) aynı `Diske kayıt` menüsündedir ve FL Studio'daki gibi varsayılan olarak açıktır. Her kaydı ses aygıtının gidiş dönüş süresi, ses ayarlarındaki `İnce ayar (sample)` değeri ve eklentilerin gecikme telafisi kadar geri alır. Kayıtları kaydedildikleri yerde tutmak için kapatın.

`Araçlar › Kaydı iptal et`, geçerli kayıt geçişinin yazdıklarını (notalarını, otomasyonunu ve ses kayıtlarını) atar ve kaydı kapatır. Çalma sürer ve kayda hazır insert'ler hazır kalır.

## Klip slotlarına kayıt

[Klip başlatma iş akışında](/wiki/layouts/) kayıtlar, Ableton Live'daki gibi Playlist yerine klip gridine gidebilir.

- Session mixer'daki arm düğmesiyle bir izi arm edin. Boş slotları durdurma karesi yerine yuvarlak bir kayıt düğmesi gösterir. O slota kaydetmek için birine tıklayın.
- Grid'in altındaki `Oturum Kaydı`, arm edilmiş izleri seçili sahneye kaydeder. Klipleri çalarken yeni notalar onlara eklenir (overdub).
- Boş bir slotun menüsündeki `Sabit kayıt uzunluğu`, bir slota kaydı 1 veya daha fazla ölçü sonra bitirir ve klip çalmaya devam eder. `Kapalı` siz durdurana kadar kaydeder.

## Döngülü kayıt ve kayıtlar

`Döngülü kayıt` açıkken kayıt, Song modunda döngü bölgesinde, Pattern modunda pattern üzerinde döner. Kapalıyken kayıt düz devam eder.

Bir ses döngüsü kaydının her geçişi sıradaki boş Playlist izine düşer ve izler bir grup oluşturur. Buna Mixer'ın `Diske kayıt` menüsündeki iki anahtar karar verir; ikisi de FL Studio'daki gibi varsayılan olarak açıktır: `Döngü kaydı çekimlerini grupla` sonraki geçişleri ilk geçişin grubuna koyar, `Playlist izlerini otomatik adlandır` onlara ilk geçişin iz adını ve rengini verir. `Ses klibini otomatik oluştur` açıkken geçerlidirler. Durdurduktan sonra neyin çalacağına `Kaydedilen notaları harmanla` karar verir: kapalıysa her geçiş susturulur, açıksa hepsi çalar. Geçişlerden tek bir kayıt oluşturmak için grubun bir izine sağ tıklayın ve `Bu kayıtlardan comp oluştur` seçin. Kayıt seçeneklerindeki `Döngü kaydından sonra yalnızca son geçiş çalar` tek bir ize geri döner.

## Metronom ve geri sayım

### Metronom

Araç çubuğundaki metronom düğmesi (ya da `Ctrl+M`), şarkı çalarken her vuruşta tık sesi verir. Her ölçünün ilk vuruşu iki yarım ses daha tiz çalar.

Sesi seçmek için düğmeye sağ tıklayın: `Hi-hat`, `Tik`, `Bip`, `Cowbell` veya `Pulse`. FL Studio kuruluysa onun kendi tık sample'ları kullanılır; değilse LYNX SHARE aynı uzunluk ve seviyede sesler çalar. Ses seviyesi `Seçenekler › Metronom sesi` ile ayarlanır. Tık sesi hiçbir zaman export'un ya da bounce'un parçası olmaz.

Tık sesini yalnızca kulaklığa ya da başka bir insert üzerinden göndermek için `Seçenekler › Ses ayarları...` yolunu açın ve Mixer bölümündeki `Metronom kanalı` ayarını yapın. `---` Master demektir.

Klip başlatma iş akışında aynı menüde ayrıca `Yalnızca kayıt sırasında etkin` bulunur.

Henüz vuruş başına vurgu ve alt bölümler yok.

### Geri sayım

Geri sayım, kayıt başlamadan önce size birkaç ölçü tık sesi verir; böylece tempoyu hissedersiniz.

1. Geri sayım düğmesine tıklayın ya da sağ tıklayıp `1 ölçü`, `2 ölçü` veya `4 ölçü` (ya da `Kapalı`) seçin. `Ctrl+P` kapalı ile en son seçtiğiniz uzunluk arasında geçiş yapar.
2. Kayıt'a, sonra Çal'a basın.
3. Metronom kapalı olsa bile geri sayım sırasında tık sesi çalar, sonra kayıt tam bir sonraki ölçüde başlar. 4/4'te 120 BPM'de 1 ölçülük geri sayım dört tık ve 2 saniyedir.

Geri sayımın uzunluğu sample'a kadar kesindir ve kayıt tam yerine konur; böylece kaydedilen ses grid'e oturur.

### Geri sayımın yakalaması: biraz erken çalmak

Çoğu zaman bir an erken başlarsınız. Yakalama açıkken, birinci vuruştan hemen önce çalınan bir nota şarkının başlangıcından önceye düşmek yerine birinci vuruşa taşınır. Geri sayım sırasında çalınan notalar atılmaz.

Kayıt düğmesine sağ tıklayın ve `Başlangıçtan hemen önce çalınan notalar başlangıca gider` menüsünü açın:

| Seçim | Başlangıçtan bu kadar önce çalınan nota başlangıca taşınır |
|---|---|
| `Kapalı (gerçek zamanlarını koru)` | hiçbir şey taşınmaz |
| `1/32 nota` | bir 1/32 nota |
| `1/16 nota` | bir 1/16 nota (varsayılan) |
| `1/8 nota` | bir 1/8 nota |
| `1/4 nota` | bir dörtlük nota |

Daha erken notalar gerçek yerinde kalır. Song modunda şarkı başlangıcından önce çalınan nota atılır. Pattern modunda daha erken bir nota, pattern daha önce çalmış gibi pattern döngüsündeki yerini alır. Başlangıç üzerinde tuttuğunuz bir nota döngünün sonunda biter. Yakalama yalnızca notalar için geçerlidir, ses için değil.

## Kayıt sırasında kendinizi duymak

İzleme (monitoring), girişinizi (mikrofonunuzu ya da gitarınızı) çalarken hoparlörden veya kulaklıktan duymak demektir. Kulaklık kullanın, yoksa mikrofon hoparlörleri duyar.

### Ne zaman duyacağınızı seçin

Her mixer insert'inin bir izleme ayarı vardır. [Mixer](/wiki/mixer/)'da insert'in giriş kutusuna sağ tıklayın ve `Harici girişi dinle` altına bakın:

| Mod | Girişi duyarsınız |
|---|---|
| `Kapalı` | hiçbir zaman |
| `Kayda hazırken` | insert kayda hazırken. Yeni insert'ler için varsayılan budur |
| `Otomatik (kayda hazırken, çalma sırasında değil)` | insert kayda hazırken ve kayıt yapıyor ya da durmuşken, ama şarkı kayıtsız çalarken değil |
| `Açık` | her zaman |

`Giriş izleme açık/kapalı (seçili mixer kanalı)` komutu seçili insert'i `Açık` ile önceki modu arasında değiştirir. Varsayılan bir tuşu yoktur; [Kısayollar](/wiki/shortcuts/) içinde bir tane atayın ya da komut paletinden çalıştırın. Bir ipucu yeni modu söyler. `Kayda hazırken` varsayılan olmadan önce kaydedilen projeler `Otomatik` ayarını korur.

Master'ın bir girişi varsa ve aynı kanallara sahip bir insert'in de varsa girişi iki kez duyarsınız. LYNX SHARE bunu kurduğunuzda sizi uyarır.

### Gecikmeyi küçük tutun

Duyduğunuz şey, insert'in efektlerinden geçmiş giriştir. Çalışmak için zaman isteyen efektler (bazı kompresörler, lineer fazlı EQ'lar, ileriye bakan plugin'ler) gecikme ekler. O gecikmeyle şarkı söylemek zordur.

`Kayıt sırasında düşük gecikme (kayda hazır veya izlenen insert'lerde gecikme ekleyen efektleri atlar)` seçeneğini açın. Kayıt düğmesinin sağ tık menüsünde ve Mixer'ın insert menüsünde `Diske kayıt` altındadır. Varsayılan olarak kapalıdır. Açıkken:

- Kayda hazır bir insert ya da izlemesi `Açık` olan bir insert, gecikme ekleyen efektleri atlar; böylece girişinizi neredeyse hiç gecikmesiz duyarsınız.
- Atlanan bir efekt amber renkte bir ışık gösterir. Üzerine gelirseniz ipucu kaç milisaniye eklediğini söyler.
- İnsert'in kayda hazırlığını kaldırdığınızda efektler geri gelir.

Bu, kaydedileni değil duyduğunuzu değiştirir. Kayıt efektlerden sonra alınıyorsa (örneğin `Efektlerden sonra`), kayıtta yine de efektler vardır.

Ayrıca `Seçenekler › Ses ayarları...` içindeki buffer boyutunu bilgisayarınızın izin verdiği kadar düşürün; bkz. [Ses ayarı](/wiki/audio-setup/). LYNX SHARE'in düşük gecikme anahtarı FL Studio'daki gibi iz başına bir bayrak değil, tek bir genel anahtardır.

## Punch ve döngülü kayıt

### Punch in ve out: tek bir cümleyi düzeltin

Punch, bir kaydın yalnızca bir bölümünü geri kalanına dokunmadan değiştirmenizi sağlar. Şarkıyı baştan çalarsınız ve yalnızca bir bölgenin içindeki ses tutulur.

1. [Playlist](/wiki/playlist/)'te döngü bölgesini yeniden yapılacak bölümün üzerine ayarlayın.
2. Kayıt düğmesinin sağ tık menüsünde `Ses: döngü bölgesinde punch in/out (içinden çalar, yalnızca bölgeyi tutar)` seçeneğini açın. Araç çubuğundaki punch düğmesi aynı işi yapar.
3. İsteğe bağlı: `Ses: pre-roll (punch-in'den veya başlangıç konumundan önce çalar)` ve `Ses: post-roll (punch-out'tan sonra çalar, sonra durur)` ayarlarını Off, 1, 2 veya 4 ölçüye getirin. Pre-roll, devreye girmeden önce müziği duymanızı sağlar.
4. Bir insert'i arm edin, sonra Kayıt'a ve Çal'a basın.

Şarkı bölgeye kadar çalar. Elde ettiğiniz ses klibi tam olarak bölgedir, bir sample bile fazla değil ve kayıt post-roll'dan sonra kendiliğinden durur.

Punch noktaları döngü bölgesinin uçlarıdır; henüz ayrı punch işaretçileri yok.

Punch ve döngülü kayıt birlikte çalışır: bir cümle için birkaç deneme almak üzere döngü bölgesini punch'layın ve `Döngülü kayıt` seçeneğini açın; bkz. [Döngülü kayıt ve kayıtlar](#loop-recording-and-takes). `Geri sayım` anahtarı da geçerlidir; bkz. [Metronom ve geri sayım](#click-and-count-in).

## Az önce çaldığınızı yakalayın

Klavyede takılırken harika bir şey çalarsınız ve kaydın kapalı olduğunu fark edersiniz. `MIDI yakala` bunu geri getirir. LYNX SHARE çaldığınız notaları tutar, böylece kaybolmazlar.

Bunu kayıt düğmesinin sağ tık menüsündeki `MIDI yakala: kayıt yapmadan az önce çalınan notalar pattern'e` girişinden ya da `Ctrl+Shift+Alt+R` ile çalıştırın. MIDI klavye, bilgisayar klavyesi ve dokunmatik klavyeyle çalışır.

### Notalar nereye gider

| Düzen | Notalar şuraya gider |
|---|---|
| Pattern ve Song modu | geçerli pattern, çaldığınız yere |
| Klip gridi görünürken [Klip başlatma düzeni](/wiki/layouts/) | arm edilmiş iz (hiçbiri arm edilmediyse gridde seçili iz). O iz bir klip çalıyorsa notalar ona eklenir. Yoksa seçili sahnenin slotunda yeni bir klip başlar ve hemen çalmaya başlar |

Bir ipucu kaç notanın yakalandığını ya da `nothing to capture (play some notes first, without recording)` bilgisini söyler. Tek bir `Ctrl+Z` yakalamanın tamamını geri alır.

### Klip gridinde tempo

Klip gridinde yakalama yaparken aktarım durmuşsa LYNX SHARE tempoyu çaldığınız cümleden okur, tıpkı Ableton Live gibi. En az üç nota gerekir; daha azında proje temposu kalır. Pattern ve Song modunda tempo hiçbir zaman değişmez.

### Bilmekte fayda var

- Aynı menüdeki `Otomasyon yakala`, az önce yaptığınız düğme ve fader hareketleri için aynısını yapar: bunlar otomasyona dönüşür.

## En iyi kaydı comp'layın

Comp'lamak, birkaç kayıttan tek bir iyi performans oluşturmak demektir. Bir kıtayı dört kez söyleyin, sonra her geçişin en iyi dizesini tutun. LYNX SHARE bunu take lane'lerle yapar ve sonuç sıradan bir ses izidir.

### Kayıtları lane'lere alın

`Döngülü kayıt` açıkken kaydedin (bkz. [Döngülü kayıt ve kayıtlar](#loop-recording-and-takes)). Her geçiş kendi Playlist izine düşer ve izler bir grup oluşturur. Birine sağ tıklayın ve `Bu kayıtlardan comp oluştur` seçin.

Grubun üstünde yeni bir comp izi belirir. Başlangıçta son geçişi çalar. Grubun izleri `Vocal (take 1)`, `Vocal (take 2)` gibi adlandırılmış take lane'lere dönüşür ve susturulur: yalnızca comp izi çalar. Grupta ses yoksa ya da zaten bir comp varsa komut gridir.

### Parçaları seçin: iki yol

Hangisi size daha iyi geliyorsa onu kullanın. İkisi de aynı işi yapar.

- **Swipe.** Bir take lane'deki klibin gövdesinde, beğendiğiniz bölümün üzerinde sürükleyin. Sürüklerken aralık gösterilir ve bıraktığınızda comp izine gider. Snap olmadan sürüklemek için `Alt` tuşunu basılı tutun. Klibin kenarları ve `Ctrl` olağan işlerini korur (yeniden boyutlandırma, kopyalama).
- **Seç, sonra gönder.** Playlist'te bir zaman seçimi yapın, take lane'e sağ tıklayın ve `Zaman seçimini comp'a gönder` seçin. Hangi lane'in klibine tıkladığınıza bakılmaksızın seçili zaman comp'a gider.

Bir lane'in o kaydın ses klibi olmayan bir bölümünü swipe'lamak, comp'u orada temizler. Her swipe tek bir geri alma adımıdır, böylece kötü bir seçimi `Ctrl+Z` geri alır.

### Tıksız geçişler

Comp bir kayıttan diğerine geçtiği yerde iki parça 5 ms boyunca eşit güçlü bir crossfade ile üst üste biner (iki kazanç bir sinüs ve bir kosinüs izler), böylece tık sesi olmaz. Bir kaydın geçişten sonrası boşsa fade sığacak şekilde kısaltılır.

### Tek bir kaydı dinleyin

Her take lane'in iz satırının solunda küçük bir dinleme düğmesi vardır. Tıklayın, comp yerine o lane çalar. Geri dönmek için yeniden tıklayın. Aynı anda yalnızca bir lane dinlenir ve bununla hiçbir şey kaydedilmez.

### Bitirin

Memnun olduğunuzda grubun bir izine sağ tıklayın ve `Comp'u birleştir (çalanı korur, kayıt şeritlerini kaldırır)` seçin. Comp izi kliplerini korur ve lane'ler gider. O ana kadar fikrinizi değiştirebilirsiniz.

Comp parçaları sıradan ses klipleridir, bu yüzden her klip gibi `.lynx` ve `.flp` içine kaydedilirler. Take lane'lerin `.als` içine geri yazılması henüz yapılmadı; dolayısıyla export edilen bir set comp'u yalnızca klipler olarak içerir.

## Kayıtlar nereye kaydedilir

- Kaydedilmiş bir proje, kayıtlarını proje dosyasının yanındaki `Audio/Recorded` içinde tutar.
- Kaydedilmemiş bir proje, Music klasörünüzdeki `LYNX/Recordings` içine kaydeder.
- Kayıtlar, ses aygıtının örnekleme hızında, 16 bit, 24 bit veya 32 bit float WAV dosyalarıdır. Format (`Dosya formatı`) ve kayıt adları `Seçenekler › Ses ayarları...` içindeki `Kayıt` altında ayarlanır.
- `Kayıtlar klasörünü aç` kayıt düğmesinin sağ tık menüsündedir. `Dosya › Kullanılmayan kayıtları sil ve kaydet...` projenin artık kullanmadığı kayıtları siler.

## Bilmekte fayda var

- Girişi olmayan kayda hazır bir insert hiçbir şey kaydetmez. LYNX SHARE size bunu söyler ve giriş kutusunu işaret eder.
- Sürücüde 30 saniyeden az yer varsa kayıt başlamayı reddeder, 10 dakikanın altında uyarır.
- `Seçenekler › Giriş sesini kaydet`, hiçbir şey kayda hazır değilken ilk iki giriş kanalını yeni bir insert'e kaydeder.
- macOS'ta sistem, ilk kaydınızda mikrofon erişimi ister.
- LYNX SHARE kayıt sırasında kapanırsa bir sonraki açılışta kurtarılan kayıtları Playlist'e koymayı önerir.

## İlgili sayfalar

- [Ses ayarı](/wiki/audio-setup/)
- [Mixer](/wiki/mixer/)
- [Otomasyon](/wiki/automation/)
- [MIDI kontrolcüleri](/wiki/midi-controllers/)
- [Sorun giderme](/wiki/troubleshooting/)
- [Donanım synth'i çalmak](/wiki/hardware-synth/)
- [Performans ipuçları](/wiki/performance-tips/)
