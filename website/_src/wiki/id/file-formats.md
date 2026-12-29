---
source: d9c02627e2
review: machine-translated parts (.agr and .scr rows, round 190zx), native review due in 0.1.36; export with video, sections, converter: machine-translated in round 193c, native review due in 0.1.36
---
LYNX SHARE menyimpan proyek sebagai file `.lynx`. Program ini juga membuka proyek dari program lain, memuat file audio yang umum, dan mengekspor audio, MIDI, dan proyek untuk program lain. Tabel mencantumkan setiap format di 0.1.33 alpha.

Proyek yang dibuka dari format program lain adalah impor. `File › Simpan` lalu menanyakan tempat menulis file `.lynx`, dan file aslinya tidak pernah diubah.

## Membuka proyek dari program lain

1. Pilih `File › Buka...` (`Ctrl+O`).
2. Pilih file `.flp`, `.als`, `.flm`, `.dawproject`, `.band`, `.blx`, `.mmp`, `.mmpz`, `.mid`, `.zip`, atau modul tracker (`.mod`, `.xm`, `.s3m`, `.it`).
3. Pilih `Bantuan › Laporan impor proyek terakhir` untuk membaca apa yang diperkirakan atau dilewati.
4. Pilih `File › Simpan` lalu tentukan tempat menulis file `.lynx`.

## Format

| Format | Buka | Simpan / Ekspor | Catatan |
|---|---|---|---|
| `.lynx` | `File › Buka...` | `File › Simpan`, dengan simpan otomatis | Format proyek milik LYNX SHARE (JSON). `File › Simpan salinan untuk LYNX yang lebih lama...` menulis salinan yang bisa dibuka 0.1.27, 0.1.28, 0.1.29, 0.1.30, 0.1.31 atau 0.1.32, dan mencantumkan apa yang tidak bisa disimpan versi itu |
| `.zip` | `File › Buka...` mengekstraknya ke folder dan membuka proyek di dalamnya | `File › Ekspor › Paket loop zip...` | Juga membuka paket loop zip FL Studio |
| `.lynxpack` | Terbuka setelah ringkasan. Sebuah bagian digabungkan ke proyek host | `File › Sesi online › Kirim proyek...` | Proyek atau bagian yang dikirim dalam [sesi online](/wiki/online-sessions/). Bagian plugin pihak ketiga dikirim sebagai render audio plus pengaturan plugin |
| `.flp` | `File › Buka...` | `File › Ekspor › Proyek FL Studio...`, proyek FL Studio 2026 atau paket loop zip | Plugin bawaan dimainkan di engine buatan ulang dengan tingkat kemiripan yang beragam. Paket FLEX tidak pernah dibuka. Saat ekspor, instrumen dan efek yang hanya ada di LYNX di-render ke audio atau ditukar dengan plugin FL terdekat, dan modulator dilewati. Lihat [Pindahan dari FL Studio](/wiki/coming-from-fl-studio/) |
| `.flm` | `File › Buka...` | `File › Simpan salinan sebagai proyek FL Studio Mobile (.flm)...` | Proyek FL Studio Mobile. Parsial: instrumen selain MiniSynth, Transistor Bass, 3x Osc, GMSynth, SuperSaw, DW Sampler, Slicer, dan DirectWave dimainkan dengan synth bawaan. Ekspor ini berupa salinan: not, tempo, mixer, instrumen milik FL Studio Mobile, DW Sampler, 3x Osc, drum kit, efek, dan otomasi level mixer, panning, efek, serta DW Sampler dan GMSynth ikut terbawa, dengan sample di sebelahnya. Dalam salinan, instrumen lain mempertahankan notnya di MiniSynth, sedangkan efek tanpa modul FLM dan otomasi target lain (kenop milik synth, plugin pihak ketiga) dibuang; sebuah jendela mencantumkan semuanya sebelum menyimpan. |
| `.als` | `File › Buka...`, set Live 11 dan 12 | `File › Ekspor › Set Ableton Live (.als)...`, untuk Live 12 atau Live 11 | Saat impor, device Live yang tidak memiliki padanan di LYNX SHARE dibuang. Saat ekspor, instrumen dan efek bawaan LYNX SHARE tidak dikonversi (Helix menjadi Wavetable), dan otomasi parameter efek serta rute antar insert dibuang. Lihat [Pindahan dari Ableton Live](/wiki/coming-from-ableton/) |
| `.dawproject` | `File › Buka...` | `File › Ekspor › DAWproject (.dawproject)...` | Format pertukaran terbuka milik Bitwig, Studio One, Cubase, dan aplikasi lain: track, folder, clip, not, audio beserta penanda warp-nya, otomasi, tempo, penanda, mixer dengan send, dan plugin VST3, VST2, dan CLAP beserta statusnya. Efek not dan ekspresi MIDI dilewati saat impor; grid clip, aransemen lain, dan beberapa detail per not dilewati saat ekspor. Kedua arah mencantumkan apa yang dilewati |
| `.band` | `File › Buka...` (paketnya, file `projectData`-nya, atau zip-nya) | Tidak | Proyek GarageBand 10 atau GarageBand untuk iOS, sebagai track Alur kerja sederhana. Parsial: track instrumen memainkan synth dan drum bawaan, kecuali instrumen Sampler yang dibuat di GarageBand untuk iOS. Proyek dari GarageBand 11 dan yang lebih lama tidak bisa dibaca |
| `.blx` | `File › Buka...`, atau foldernya dengan impor `Folder...` Alur kerja sederhana | Tidak | Proyek BandLab yang diunduh oleh Cakewalk atau Sonar, sebagai track Alur kerja sederhana dengan region, tempo, nada dasar, mix, otomasi volume dan pan, dan efek umum. Parsial: suara instrumen BandLab dan pedal lainnya dicantumkan di laporan impor |
| `.mmp`, `.mmpz` | `File › Buka...`, drop di jendela, atau klik ganda di Browser | Tidak | Proyek LMMS 1.2 dan 1.3: track Song Editor beserta pattern-nya, editor Beat/Bassline (Pattern) sebagai pattern, track sampel, otomasi volume, pan, pitch, level mixer, dan tempo, serta mixer FX dengan send-nya. TripleOscillator dimainkan di 3x Osc, AudioFileProcessor di Sampler, Kicker di LYNX Kick, dan Sf2 Player di LYNX Soundfont. Parsial: instrumen lain menjadi channel Sampler kosong, dan efek LADSPA, sebagian besar efek LMMS, sampel DrumSynth, dan controller dicantumkan di laporan impor |
| `.mid`, `.midi` | `File › Buka...` membuat proyek baru. `File › Impor › File MIDI...` dan Piano Roll mengimpor ke proyek yang sedang terbuka | `File › Ekspor › File MIDI...` (`Ctrl+Shift+M`) | |
| `.mod`, `.xm`, `.s3m`, `.it` | `File › Buka...` | Tidak | Modul tracker (ProTracker, FastTracker 2, Scream Tracker 3, Impulse Tracker). Instrumennya menjadi channel Sampler dengan sample-nya, lagunya menjadi klip pattern dengan perubahan temponya, dan `Tampilan › Tracker` mengedit not-notnya. Sebagian: efek seperti slide, vibrato dan arpeggio, envelope, serta perubahan volume pada not yang sedang berbunyi dicantumkan di laporan impor |
| `.wav` | Sebagai sample atau clip audio. Cue point dan region-nya tampil sebagai bendera di clip, dan `Salin marker file ke Playlist` di menu clip menjadikannya marker lagu | `File › Ekspor › File Wave...`, 16 bit, 24 bit, atau 32 bit float | Dither, informasi tempo, marker loop, dan marker Playlist bersifat opsional |
| `.mp3` | Sebagai sample atau clip audio | `File › Ekspor › File MP3...` | Bitrate konstan, atau variabel (VBR, kualitas 0 sampai 9) |
| `.ogg` | Sebagai sample atau clip audio | `File › Ekspor › File OGG...` | |
| `.flac` | Sebagai sample atau clip audio | `File › Ekspor › File FLAC...`, kompresi 0 sampai 8 | Lossless di setiap level |
| `.aif`, `.aiff` | Sebagai sample atau clip audio | `File › Ekspor › File AIFF...`, 16 bit atau 24 bit | |
| `.m4a`, `.aac` | Sebagai sample atau clip audio | `File › Ekspor › File M4A...` (`.m4a`) | AAC (dan Apple Lossless dalam `.m4a`). Dibuka dengan decoder sistem di Windows dan macOS; di Linux dengan ffmpeg, jika terpasang (jika tidak, LYNX SHARE menjelaskan cara memasangnya). Tercantum di Browser seperti sample lain. Ekspor: AAC dengan encoder sistem di Windows dan macOS; tidak tersedia di Linux |
| `.wv` | Sebagai sample | Tidak | Sample WavPack, seperti yang disertakan di paket FL Studio |
| `.opus`, `.webm`, `.weba`, `.mka` | Sebagai sample atau clip audio | Tidak | Opus (Ogg Opus, juga di dalam `.ogg`) dan audio WebM / Matroska dengan Opus atau Vorbis, dibaca sendiri oleh LYNX SHARE di semua sistem (tanpa ffmpeg). `.webm` atau `.mkv` yang memiliki track video dibuka sebagai video |
| `.sf2`, `.sf3` | Dimainkan oleh LYNX Soundfont. Preset juga bisa dibuka sebagai program DirectWave: `Buka di DirectWave` atau `Kirim ke DirectWave terpilih` di Browser, atau `Buka program / bank...` milik DirectWave | Tidak | SoundFont. Sebagai program DirectWave, zone, loop, tuning, envelope volume, filter, envelope modulasi, dan vibrato dipetakan ke kontrol DirectWave |
| `.sfz` | Klik ganda di Browser, drop di Channel Rack, atau `Buka program / bank...` milik DirectWave | Tidak | Instrumen SFZ beserta sample yang disebut file itu (dimainkan LYNX Soundfont) |
| `.dwp`, `.dwb` | Klik ganda di Browser, drop di Channel Rack, atau `Buka program / bank...` milik DirectWave | Simpan program dan bank DirectWave | Program dan bank DirectWave. Sample dicari di tempat DirectWave mencarinya |
| `.gig` | Sebagai channel DirectWave | Tidak | Instrumen GigaStudio: layer velocity, round robin, sample release-trigger, keyswitch, loop, tuning, envelope amp, dan sample terkompresi. Filter, LFO, dan crossfade dicantumkan di laporan impor |
| `.nki` | Sebagai channel DirectWave, atau `Buka program / bank...` milik DirectWave | Tidak | Instrumen Kontakt yang tidak dilindungi (Kontakt 1 sampai 8): zone, loop, tuning, round robin, grup release-trigger dan keyswitch. Instrumen yang memakai skrip membawa sample dan mapping-nya. Library yang dilindungi ditolak dan tidak pernah didekripsi: untuk library itu, muat Kontakt sebagai plugin |
| `.exs` | Klik ganda di Browser, drop di Channel Rack, atau `Buka program / bank...` milik DirectWave | Tidak | Instrumen EXS24 / Sampler dari Logic |
| `.dspreset` | Klik ganda di Browser, drop di Channel Rack, atau `Buka program / bank...` milik DirectWave | Tidak | Preset Decent Sampler |
| `.ncw` | Sebagai sample atau clip audio | Tidak | Sample terkompresi Kontakt |
| `.fst` | Dari Browser | Tidak | Preset plugin bawaan FL Studio. Hanya untuk plugin yang memiliki engine di LYNX SHARE |
| `.fsc` | Piano Roll dan Editor event | Piano Roll dan Editor event | File skor dan otomasi FL Studio |
| `.agr` | `Impor file groove...` di Groove Pool | Tidak | File groove Ableton Live: timing dan aksen not dari templat, Base, Quantize, Timing, Random, dan Velocity. Groove Pool milik set Live ikut masuk bersama `.als` |
| `.scr` | Tercantum di `Tata letak` pada menu keyboard ketik, dari folder `Typing to piano` milik FL Studio dan folder milik LYNX SHARE sendiri | Tidak | Tata letak keyboard ketik FL Studio. Sebagian: not tiap tombol dan tombol yang dikunci dibaca |
| `.lynxpreset`, `.fxp`, `.fxb`, `.vstpreset` | `Muat file preset...` di menu preset plugin yang di-host | `Simpan preset...` dan `Ekspor file preset...` | Preset plugin pihak ketiga. `.fxp` dan `.fxb` untuk plugin VST2 dan `.vstpreset` untuk plugin VST3, dan hanya selama plugin berjalan di dalam LYNX SHARE |
| File video | `File › Impor › File video...` menaruh video di Playlist | `Video (MP4)` di bawah `Simpan juga` di jendela ekspor | Impor memakai decoder sistem di Windows dan macOS, dan membutuhkan FFmpeg di Linux. Ekspor membutuhkan FFmpeg |

## Ekspor lainnya

| Perintah | Fungsinya |
|---|---|
| Opsi `File` di jendela ekspor | Stem: satu file per insert mixer, per channel, atau per channel hanya dengan instrumen |
| `Output perangkat keras, satu channel masing-masing (LYNX)` di kotak `Channel` pada jendela ekspor | Satu file dengan satu channel untuk setiap output perangkat audio, sesuai kotak output Mixer mengirim insert ke sana (bed 5.1 atau 7.1, stem untuk rig live). WAV atau AIFF; FLAC sampai 8 channel |
| `File › Ekspor › Semua track Playlist` | Satu file per track Playlist |
| `File › Ekspor › Semua grup track Playlist` | Satu file per grup track |
| `File › Ekspor › Master...` | Me-render proyek dan me-master-nya ke target loudness, di komputer Anda |
| `File › Ekspor › Untuk aplikasi lain...` | Satu folder berisi stem, file MIDI, set Ableton Live, proyek FL Studio, mixdown, dan README, di-zip kalau Anda mau |
| `File › Ekspor › Tulang proyek...` | Menulis preset dan skor channel dan efek ke sebuah folder |

Jendela ekspor me-render lagu, pattern saat ini, atau seleksi Playlist.

## Dari command line

Di Windows programnya adalah `LYNX.exe`. Di macOS dan Linux namanya `LYNX`.

```
LYNX.exe project.lynx                       open a project (any file File › Open takes)
LYNX.exe --export project.flp out.flac      render the song (wav, flac, ogg, mp3, aif; m4a on Windows and macOS)
LYNX.exe --stems project.flp base.wav       one WAV per mixer insert that has sound
LYNX.exe --export-flp project.lynx out.flp  write an FL Studio project
```

`--export`, `--stems` dan `--export-flp` juga menerima `.als` sebagai input.

## Baik diketahui

- File audio yang lebih panjang dari 30 detik di-stream dari cache disk.
- `.flp`, `.als`, `.flm`, `.dawproject`, `.band`, `.blx`, atau `.mmp` / `.mmpz` tidak pernah ditulis saat Anda menyimpan. Perintah ekspor menulis file baru.
- File `.wv`, `.opus`, `.webm`, `.weba`, dan `.mka` hanya bisa dibaca.
- `.zip` diekstrak ke folder dulu, lalu proyek di dalamnya dibuka.
- File `.bwproject` milik Bitwig Studio sendiri tidak bisa dibuka. Ekspor DAWproject dari Bitwig lalu buka itu, dan untuk kembali pakai `File › Ekspor › DAWproject (.dawproject)...`.

## Terkait

- [Mengimpor proyek](/wiki/importing-projects/)
- [Ekspor](/wiki/exporting/)
- [Command line](/wiki/command-line/)
- [Pindahan dari FL Studio](/wiki/coming-from-fl-studio/)
- [Pindahan dari Ableton Live](/wiki/coming-from-ableton/)
