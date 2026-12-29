---
source: 619d0ae31a
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![Klip başlatma iş akışı: Playlist'in yanında sahneli bir klip gridi](/assets/img/cliplaunch.webp)

LYNX SHARE Pattern iş akışıyla açılır: bir Channel Rack, pattern'ler ve bir Playlist. Klip başlatma iş akışı isteğe bağlıdır ve Playlist'in yanına sahneli bir klip gridi ekler. LYNX SHARE `.als` set'lerini okur ve yazar. Ableton ile bağlantısı yoktur.

Bu sayfa Bitwig Studio kullanıcıları için de geçerlidir: klip gridi aynı şekilde çalışır ve Bitwig'in DAWproject dosyaları (`.dawproject`) `Dosya › Aç...` ile açılır, `Dosya › Dışa aktar › DAWproject (.dawproject)...` ile yazılır.

## İlk adımlarınız

1. **Düzeni seçin.** LYNX SHARE ilk açıldığında bir karşılama kartı nereden geldiğinizi sorar. `Ableton Live veya Bitwig` düğmesine tıklayın: Klip başlatma iş akışı açılır. Daha sonra `Görünüm › Yerleşim › Klip başlatma (Ableton Live)` istediğiniz zaman ona geçirir.
2. **Bir slotu doldurun.** Browser'dan bir sample'ı veya pattern'i bir slota sürükleyin ya da boş bir slota sağ tıklayıp `Buraya bir pattern koy` seçeneğini seçin.
3. **Başlatın.** Bir klibin solundaki üçgene ya da tüm satırı başlatmak için `Sahneler` sütunundaki bir sahnenin üçgenine tıklayın. Ya da `.als` set'lerinizden birini açın (aşağıda).

Live'dan farklı olanlar:

- Playlist aranjmandır ve izleri gridin sütunlarıdır. Bir klip başlatmış iz, `Playlist'e dön` düğmesine basana kadar gridde kalır.
- Grid dışında tuşlar FL Studio'yu izler. `Ctrl+Z` bir adımı geri alır, tekrar basılırsa yineler.
- Live'ın kendi cihazlarından yalnızca bazıları dönüştürülür (bkz. Bilmekte fayda var). Üçüncü taraf plugin'ler durumlarıyla birlikte gelir.
- Pattern iş akışı, yani FL Studio'nun Channel Rack ve pattern'lerle çalışma biçimi, aynı proje üzerinde çalışır.

## Bir Live set'i açma

1. `Dosya › Aç...` (`Ctrl+O`) komutunu seçin ve `.als` dosyasını seçin. Live 11 ve Live 12 ile kaydedilmiş set'ler okunur.
2. Set'in Session klipleri ve sahnelerinin gittiği klip gridiyle çalışmak için `Görünüm › Yerleşim › Klip başlatma (Ableton Live)` komutunu seçin.
3. Gridi, Playlist'i ya da ikisini birden göstermek için Playlist'in başlık çubuğundaki `Grid / Both / Song` anahtarını kullanın.
4. `Dosya › Kaydet` komutunu seçin. Bir `.lynx` dosyasının nereye yazılacağını sorar. `.als` değişmez.

`Görünüm › Yerleşim › Pattern (FL Studio)` geri döner. Aynı seçenek `Seçenekler › Genel ayarlar...` içindedir. Pattern'ler ve Channel Rack her iki düzende de kullanılabilir kalır.

## Neyin karşılığı ne

| Live'da | LYNX SHARE'de |
|---|---|
| Session görünümü | Klip başlatma iş akışının klip gridi |
| Arrangement görünümü | Playlist |
| İzler | Playlist izleri; klip gridinin sütunlarıdır |
| Sahneler | Sahneler, klip gridinin satırları. Bir sahne, başlatıldığında tempoyu ayarlayabilir |
| Başlatma kuantizasyonu | `Global`, `Yok`, 8 ölçüden 1 ölçüye kadar ya da 1/2 ile 1/32 arası bir nota değeri; isterseniz klip başına |
| Başlatma modları | `Tetik`, `Gate`, `Aç/kapa` ve `Tekrar` |
| Follow action'lar | Her biri için bir olasılıkla A eylemi ve B eylemi |
| Klip durdurma düğmeleri | Boş bir slotta durdurma düğmesi olabilir |
| Back to Arrangement | `Playlist'e dön` |
| Warp modları | Klip başlatma iş akışının klip görünümünde `Vuruş`, `Tonlar`, `Doku`, `Re-Pitch`, `Karmaşık` ve `Complex Pro`; bkz. [Stretch ve warp modları](/wiki/stretch-and-warp-modes/) |
| Simpler, Sampler ve drum rack'ler | LYNX SHARE sampler'ları |
| `.als` set'i | `.lynx` proje dosyası |

## Klip gridi

Bir slot bir pattern klibi ya da bir ses klibi tutar.

- Bir iz aynı anda tek klip çalar. Başlatılan klip çalanın yerini alır.
- Başlatma, başlatma kuantizasyonunun sonraki step'ini bekler.
- `Legato`, yeni klibi, yerini aldığı klibin ulaştığı konumdan başlatır. `Döngü` klip başınadır.
- Sahneler eklenebilir, silinebilir ve yeniden adlandırılabilir.
- Klip başlatmış bir iz, `Playlist'e dön` düğmesine basana kadar Playlist'te sessiz kalır. Bir seçenek, transport durduğunda izleri geri verir.

Follow action'lar, klibin belirli sayıda ölçüsünden veya geçişinden sonra çalışır. Eylemler şunlardır: `Eylem yok`, `Durdur`, `Yeniden çal`, `Önceki`, `Sonraki`, `İlk`, `Son`, `Herhangi` ve `Diğer`. Bir anahtar, follow action'ları tüm grid için açar veya kapatır.

Birkaç klip seçin ve menülerinde `Takip eylemi zinciri oluştur` seçeneğini seçin (`Ctrl+Shift+Enter`), tıpkı Live'daki gibi: her klip bir kez çalar ve sonrakine geçer, sonuncusu ilkine geri atlar. Klip başlatma iş akışının gridine veya Playlist'ine bırakılan ses projenin temposuna warp edilir (LYNX extras içinde `Klip başlatma iş akışında bırakılan ses tempoyu izler`).

## Bir .als'den neler içe aktarılır

- MIDI, ses, grup ve return izleri, tempo, ölçü işareti, locator'lar, döngü, mixer ayarları (ses, pan, mute, solo, send'ler) ve bunların otomasyonu.
- Aynı plugin kuruluysa durumlarıyla birlikte VST2 ve VST3 plugin'leri. Bkz. [Üçüncü taraf plugin'ler](/wiki/plugins/).
- Session klipleri ve sahneler, başlatma modları, kuantizasyon, legato, loop, follow action'lar ve durdurma düğmeleriyle birlikte klip gridine. Bunları sahne başına bir bölüm olacak şekilde Playlist'e yerleştirmek için `Seçenekler › Genel ayarlar...` içindeki `Live setlerinin oturum klipleri` ayarını değiştirin.
- MIDI klip zarfları (Live'ın klip otomasyonu), klibin pattern'inin olay şeritleri olarak. Dönüştürülmeyen cihazların zarfları raporda listelenir.
- Bir klibin sınırları dışındaki notalar. Bir kez çalan klip bunları korur; böylece sınırlarını taşıdığınızda ve set yeniden export edildiğinde geri gelirler.
- Warp işaretçileri.

## Bir .als export etme

1. `Dosya › Dışa aktar › Ableton Live seti (.als)...` komutunu seçin.
2. `Şunun için kaydet` altında `Live 12` veya `Live 11 (Live 12'de de açılır)` seçeneğini seçin.
3. `Sample'lar` altında, onları set'in proje klasörüne kopyalayın ya da bulundukları yerden başvurun.
4. Bir klasör seçin. Set `<name> Project/<name>.als` olarak kaydedilir.

| Yazılanlar | Yazılmayanlar |
|---|---|
| Kanal başına bir MIDI izi, notaları MIDI klibi olarak | LYNX SHARE'in kendi enstrümanları ve efektleri; Helix ise Wavetable olur. İzleri ve notaları korunur |
| Stretch, transpoze, gain, fade ve warp moduyla ses izleri | Efekt parametrelerinin otomasyonu |
| Gruplar, return'ler ve send'ler | Insert'ten insert'e yönlendirmeler |
| Durumlarıyla VST2 ve VST3 plugin'leri | |
| İşaretçiler ile ses, pan ve tempo otomasyonu | |
| İzin ses, pan ve send'lerinin MIDI klip zarfları | |
| Klip gridi Session klipleri ve sahneler olarak, rack'ler ve Drum Rack'ler | |

Export'tan sonra bir rapor, dışarıda bırakılanları listeler.

## Live'ın cihazları ve neye dönüştükleri

Bir `.als` set'i açtığınızda her Live cihazı bu tabloda aranır. Tablonun belirttiği yerlerde cihazın ayarları ve otomasyonu gelir; içe aktarma raporu dışarıda kalan her şeyi listeler.

| Live cihazı | LYNX SHARE'de olan |
|---|---|
| Simpler, Sampler | Bölgeleri, zarfları, filtresi ve döngüsüyle bir Sampler kanalı |
| Drum Rack, Instrument Rack, Audio Effect Rack | Zincirleri ve makrolarıyla Drum Rack, Instrument Rack ve Audio Effect Rack |
| Operator | Tetra |
| Wavetable | Helix |
| Meld | Braid |
| Drift | Dahili Synth |
| EQ Eight | Facet EQ |
| EQ Three | Prism Multiband (3 bant) |
| Channel EQ | EQ |
| Utility | Utility |
| Delay, Echo | Echoform |
| Grain Delay | Pitch modunda Echoform |
| Reverb | Atrium |
| Hybrid Reverb | Atrium (Shimmer için Halo), Fruity Convolver, Facet EQ ve Utility'den kurulmuş bir Audio Effect Rack |
| Compressor | Crest Compressor (Expand modunda Sentry Gate) |
| Glue Compressor | Bus stilinde Crest Compressor |
| Multiband Dynamics | Prism Multiband |
| Limiter | Apex Limiter |
| Gate | Sentry Gate |
| Saturator | Ember Saturator |
| Overdrive | Distortion |
| Amp | Fret Channel (yaklaşık) |
| Cabinet | Facet EQ (yaklaşık) |
| Pedal, Dynamic Tube | Ember Saturator (yaklaşık) |
| Drum Buss | Anvil Bus |
| Roar | Ember Saturator veya Lo-fi, Filter, Facet EQ, Crest Compressor ve Utility'den kurulmuş bir Audio Effect Rack |
| Auto Filter, Auto Filter Legacy | Filter; LFO'su veya envelope follower'ı için bir Peak Controller ile |
| Chorus-Ensemble, Chorus Legacy | Chorus |
| Auto Pan-Tremolo | Auto-pan (yaklaşık) |
| Auto Pan Legacy | Panlayıcı olarak kullanıldığında Auto-pan |
| Phaser-Flanger | Fruity Phaser, Fruity Flanger veya Orbit (Doubler), moduna göre |
| Spectrum | Wave Candy |
| Redux | Lo-fi |
| Erosion, Erosion Legacy | Corrode |
| Vinyl Distortion | Platter |
| Corpus | Soundboard |
| Spectral Time | Timeprism |
| Spectral Resonator | Harmonia |
| Looper | Boş bir Edison ya da susturulmuş bir Utility |
| Arpeggiator | Kanalın arpejiatörü |
| Chord, Pitch, Velocity, Note Length | Kliplerin notalarına yazılır |
| MIDI Effect Rack | Cihazları izdeki gibi ya da notalara yazılmış olarak |
| VST, VST3 ve AU plugin'leri | Aynı plugin, kayıtlı durumuyla |

Bu Live cihazlarının henüz karşılığı yok. Atılırlar ve içe aktarma raporu onları listeler: Analog, Electric, Tension, Collision, Impulse, Drum Sampler, External Instrument, Beat Repeat, Vocoder, Auto Shift, Shifter, Resonators, Redux Legacy, Filter Delay, Tuner, External Audio Effect, eski Phaser, Flanger ve Frequency Shifter, Scale, Random ve CC Control MIDI efektleri ile Max for Live cihazları. Atılan bir enstrüman, izini dahili Synth ile bırakır; böylece notalar yine çalar.

## Bilmekte fayda var

- Live'ın kendi cihazlarının çoğu LYNX SHARE'in kendi cihazları olarak ayarları ve otomasyonlarıyla gelir: EQ Eight, EQ Three, Channel EQ, Compressor, Glue Compressor, Multiband Dynamics, Limiter, Gate, Utility, Reverb, Hybrid Reverb, Delay, Echo, Grain Delay, Auto Filter, Saturator, Overdrive, Roar, Erosion, Vinyl Distortion, Corpus, Chorus-Ensemble, Redux, Auto Pan, Drum Buss, Spectral Time, Spectral Resonator, Looper, Simpler, Sampler, Drift, Operator, Wavetable ve Meld; yaklaşık olarak da Amp, Cabinet, Pedal, Dynamic Tube, Auto Pan-Tremolo ve Phaser-Flanger. Diğerleri atılır ve içe aktarma raporunda listelenir.
- Instrument ve Audio Effect Rack'leri zincirleri, bölgeleri ve makrolarıyla gelir ve bir Drum Rack, LYNX SHARE'in Drum Rack'i olur. Live'ın Arpeggiator'ı kanalın arpejiatörü olur. Pitch, Velocity, Chord, Note Length ve MIDI Effect Rack'ler notalara yazılır.
- İçe aktarma raporu dışarıda bırakılanları listeler.
- Device View'da bir rack, zincirlerinin cihazlarını satır içinde gösterir; Macro Map modu (rack'in `Map` düğmeleri) Live'daki gibi bir cihaz parametresini bir makroya verir.
- Session mixer'da Live'ın Solo / Cue anahtarı vardır; kulaklığınız için bir `Cue Out` ve bir `Cue ses düzeyi` içerir.
- Live, export edilmiş bir set'te üst üste binen ses kliplerini kırpar.
- Bir Live set'indeki warp işaretçileri içe aktarmada korunur ve export'ta geri yazılır.

## İlgili sayfalar

- [Playlist](/wiki/playlist/)
- [Yerleşimler](/wiki/layouts/)
- [Proje içe aktarma](/wiki/importing-projects/)
- [Dosya formatları](/wiki/file-formats/)
- [Tek programda iki iş akışı](/why/#workflows)
- [Learn: eğitimler](/learn/)
