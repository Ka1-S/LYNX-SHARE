---
source: d6e920a0fe
review: export with video, sections, converter: machine-translated in round 193c, native review due in 0.1.36
---
![Jendela ekspor dengan WAV terpilih: rentang, tail, dan file di kiri, format di kanan, opsi mix di bawah](/assets/img/wiki/export.webp)

Semua yang keluar dari LYNX SHARE lewat `File › Ekspor`. Format audio (WAV, MP3, OGG, FLAC, AIFF, dan M4A) memakai satu jendela ekspor. MIDI, proyek FL Studio, set Ableton Live, file DAWproject, dan proyek zip memiliki entri sendiri di menu yang sama. Format `MID` di jendela ekspor menulis not sebagai file MIDI, sendiri atau di samping audio (`Simpan juga`), dan `File › Ekspor › File MIDI...` membuka jendela itu dengan `MID` terpilih.

## Mengekspor lagu sebagai WAV

1. Pilih `File › Ekspor › File Wave...`.
2. Biarkan `Rentang` pada `Song (Playlist)` dan `File` pada `Satu file (mix)`.
3. Pilih `Kedalaman bit`: 16 bit, 24 bit, atau 32 bit (float).
4. Atur `Tail` ke `Biarkan sisa` supaya reverb dan release berbunyi sampai habis setelah bar terakhir.
5. Klik `Ekspor...`, pilih nama dan folder, lalu tunggu render selesai.
6. Setelah selesai, LYNX SHARE melaporkan ke mana file disimpan dan level puncaknya.

`Ctrl+R` membuka jendela dengan format yang terakhir Anda ekspor. `Ctrl+Shift+R` membukanya pada MP3.

## Apa yang di-render

| Pengaturan | Fungsinya |
|---|---|
| `Rentang` | `Song (Playlist)`, `Pattern saat ini`, atau `Pilihan Playlist` |
| `Putar` | Berapa kali rentang diputar di dalam file, dari `Sekali` sampai 16 kali |
| `Tail` | `Potong sisa` berhenti tepat di akhir. `Biarkan sisa` membiarkan suara berbunyi sampai habis. `Lipat sisa` mencampur ekornya ke awal, untuk loop |
| `Tail terpanjang` | 3, 6, 12, atau 30 detik. Ekor berhenti lebih awal kalau suaranya sudah menghilang |
| `File` | Satu file, atau stem (lihat di bawah) |

## Format output

Tombol-tombolnya memilih format. M4A hanya tersedia kalau sistem memiliki encoder AAC: di Windows dan macOS, tidak di Linux. `Simpan juga` menulis format lain dari render yang sama, dengan nama yang sama.

| Format | Opsi |
|---|---|
| WAV | `Kedalaman bit`: 16 bit, 24 bit, atau 32 bit (float). `Dither`: `Mati`, `TPDF`, atau `TPDF + pembentukan noise` |
| MP3 | `Bitrate`, konstan |
| OGG | Bitrate |
| FLAC | `Kedalaman bit`, `Kompresi` dari `0 (tercepat)` sampai `8 (terkecil)`, `Dither`. Lossless di setiap level |
| AIFF | `Kedalaman bit`: 16 bit atau 24 bit. `Dither` |
| M4A | `Bitrate`: 96, 128, 160, atau 192 kbps. AAC, ditulis oleh encoder sistem |

`Sample rate` dan `Channel` berlaku untuk semua format. `Channel` adalah `Stereo`, `Mono (kedua sisi dicampur)`, `Mono (kiri saja)`, atau `Mono (kanan saja)`.

## Opsi mix

| Pengaturan | Fungsinya |
|---|---|
| `Normalisasi (puncak ke 0 dB)` | Menaikkan atau menurunkan seluruh file sampai puncak tertingginya mencapai skala penuh |
| `Efek master` | Mati: efek insert Master di-bypass |
| `Efek insert` | Mati: efek insert lainnya di-bypass |
| `HQ untuk semua plugin` | Plugin memakai kualitas render. Mati: ekspor memakai kualitas pemutaran |
| `Pemanasan plugin` | Plugin pihak ketiga memproses sejenak keheningan sebelum ekspor dimulai |
| `Nonaktifkan polifoni maksimum` | Menghapus batas voice channel, jadi tidak ada not yang terpotong |
| `Pangkas senyap dari kompensasi delay` | Menghapus keheningan yang ditambahkan kompensasi latensi plugin di awal |
| `Informasi tempo`, `Marker loop`, `Marker playlist` | Khusus WAV: menyimpan tempo, loop, dan marker Playlist di dalam file |
| `Tampilkan file setelah selesai` | Membuka file manager pada hasilnya |

## Kualitas ekspor: apa yang bisa terdengar berbeda dari pemutaran

Ekspor me-render lebih cepat dari real-time, dan dengan `HQ untuk semua plugin` aktif (bawaan) beberapa plugin bawaan beralih ke mode render yang lebih halus, seperti di FL Studio. File lalu bisa sedikit berbeda dari yang Anda dengar saat diputar. Berikut yang berubah:

| Plugin | Dalam ekspor |
|---|---|
| Sampler, clip audio, Slicex | Interpolasi sinc 32 titik alih-alih pengaturan `Kualitas resampling` (24 titik secara bawaan) |
| Sytrus (juga di dalam Vocodex) | Oversampling render patch dan tabel yang lebih halus: sebagian besar patch berjalan dengan oversampling 8 kali |
| 3x Osc | Render HQ FL Studio: oscillator anti-aliasing me-render beberapa salinan dengan fase bergeser |
| Fruity Granulizer | Sinc 32 titik alih-alih 24 titik |
| Wave Traveller | Sinc 256 tap alih-alih kurva 6 titik |
| Ogun | Kualitas 4, apa pun pengaturan patch-nya |
| Love Philter | Oversampling dua kali, dengan langkah yang lebih halus |
| Fast Dist, distorsi Fruit Kick, Fruity WaveShaper | Kurva shaper yang diinterpolasi; sakelar HQ WaveShaper dipaksa aktif |

Dengan `HQ untuk semua plugin` mati, ekspor memakai kualitas pemutaran untuk semua ini, jadi file sama dengan yang Anda dengar. Ekspor real-time (melalui hardware) selalu diputar dengan kualitas pemutaran.

Beberapa hal berubah di setiap ekspor, apa pun kata `HQ untuk semua plugin`:

- Sawer, SimSynth, Drumaxx, dan PoiZone me-render dalam langkah FL Studio sendiri sebesar satu tick dari PPQ proyek, seperti render FL Studio. Saat Anda memutar, mereka mengikuti buffer audio.
- LYNX SoundFont dan audio video menunggu file-nya selesai dimuat, jadi tidak ada yang terlewat di awal.
- Sampler yang mempertahankan pitch saat di-stretch mendapat pitch shifter untuk setiap suara sekaligus, jadi tidak ada not yang mulai terlambat.

## Dither

`Dither` menambahkan noise sangat kecil sebelum sample dibulatkan ke 16 atau 24 bit. Ia mengubah galat pembulatan, yang akan mengikuti musik dan bisa terdengar seperti dengung kasar pada fade yang pelan, menjadi desis tetap jauh di bawah musik.

| Pilihan | Fungsinya |
|---|---|
| `Mati` | Sample hanya dibulatkan. Pilih ini saat file akan diteruskan ke program lain yang bekerja pada kedalaman lebih tinggi |
| `TPDF` | Noise segitiga sebesar ±1 langkah bit terakhir, dither standar. Desisnya rata di seluruh spektrum |
| `TPDF + pembentukan noise` | Noise yang sama, dengan galat pembulatan didorong ke frekuensi tertinggi, tempat telinga paling tidak peka. Ini bawaan |

Dither hanya berlaku untuk WAV, FLAC, dan AIFF 16 dan 24 bit. File 32-bit float menyimpan setiap nilai dengan tepat, dan encoder MP3, OGG, dan M4A melakukan pembulatannya sendiri. Noise dither selalu dimulai dengan cara yang sama, jadi dua ekspor dari lagu yang sama identik.

## Kualitas resampling

Sample yang diputar pada pitch lain, atau pada sample rate selain miliknya sendiri, harus dibaca di antara nilai-nilai yang tersimpan. `Pengaturan › Audio › Kualitas resampling` memilih caranya, seperti pengaturan FL Studio: `Linear 2 titik` dan `Hermite 6 titik` paling ringan, pilihan `sinc` lebih bersih, dan makin banyak titik, makin sedikit aliasing pada pitch tinggi tetapi makin besar CPU. Bawaannya, sinc 24 titik, sama dengan FL Studio. Mulai 64 titik ke atas, biaya CPU saat diputar naik banyak.

Pengaturan ini untuk pemutaran. Dengan `HQ untuk semua plugin` aktif, ekspor memakai sinc 32 titik, seperti render FL Studio. Saat mati, ekspor memakai pengaturan ini.

## Stem dan track

![Jendela ekspor diatur ke FLAC dengan satu file per insert mixer, total sembilan file](/assets/img/wiki/export-flac-stems.webp)

`File` memiliki tiga mode stem:

- `Satu per insert mixer (stem)`: satu file untuk setiap insert yang mengeluarkan suara.
- `Satu per channel (stem)`: satu file untuk setiap channel yang diputar.
- `Satu per channel, hanya instrumen (tanpa send atau bus)`.

Centang `Juga mix penuh` untuk mendapatkan mix di samping stem. Baris di bagian bawah menunjukkan berapa file yang akan ditulis.

Ketika lagu memiliki bagian di jalur Sections, `Satu file per bagian` memotongnya pada bagian-bagian itu dan menamai setiap file sesuai bagiannya. Dengan stem, setiap bagian mendapat set sendiri. Tombol di sampingnya (awalnya `Semua`) membuka daftar bagian: hapus centang pada bagian yang tidak Anda inginkan sebagai file. Centangnya disimpan bersama proyek. Untuk menentukan namanya sendiri, tulis `$section` di nama file: `$section` saja menghasilkan `Rain.wav` dan `Door.wav`, dan bagian kedua yang bernama Rain menjadi `Rain 2.wav`. Dengan `Video (MP4)` dicentang, setiap bagian juga mendapat videonya sendiri. Bagian tanpa klip video tidak mendapatkannya, dan pesan di akhir menyebutkan namanya. Dengan `Tail` pada `Biarkan sisa`, suara sebuah bagian berbunyi terus melewati akhirnya, dan videonya berjalan selama itu juga, masuk ke gambar bagian berikutnya. Pilih `Potong sisa` untuk video yang berakhir tepat bersama bagiannya.

`File › Ekspor › Semua track Playlist` dan `Semua grup track Playlist` menulis satu file per track atau per grup Playlist. Di menu Mixer, `Perekaman ke disk › Render track yang disiagakan ke file wave...` (`Alt+R`) membuka jendela ekspor hanya untuk insert yang disiagakan.

## Mengubah banyak file sekaligus

`Alat › Ubah file audio...` mengubah file audio atau seluruh folder menjadi WAV, AIFF, FLAC, MP3, OGG, atau M4A, tanpa proyek. M4A hanya ada di Windows dan macOS.

1. Letakkan file atau folder di jendelanya, atau pakai `Tambah file...`.
2. Pilih formatnya di `Ubah ke`, dan apakah file baru disimpan `Di samping tiap file sumber` atau `Ke satu folder`.
3. Klik `Ubah`.

File sumber tidak pernah diubah, dan tidak ada file yang sudah ada yang diganti: di `Jika nama terpakai` Anda memilih antara `Tambah nomor` dan `Lewati file`. `Pertahankan tag, marker, dan loop` membawanya serta jika format baru bisa menyimpannya. `Level`, `Hening di kedua ujung`, dan `Fade in dan fade out` tidak mengubah apa pun sampai Anda mengaturnya.

Untuk file yang tidak bisa diubah formatnya, alasannya tertulis di daftar. Di Browser, klik kanan file atau folder dan pilih `Ubah...`.

## Entri lain di menu Ekspor

| Perintah | Tombol | Fungsinya |
|---|---|---|
| `File MIDI...` | `Ctrl+Shift+M` | Menulis not sebagai file MIDI standar (`.mid`) |
| `Master...` | `Ctrl+Alt+M` | Me-render proyek dan me-master-nya ke target loudness dalam LUFS, di komputer Anda |
| `Paket loop zip...` | tidak ada | Proyek beserta semua sample yang dipakainya dalam satu `.zip`, sebagai paket loop zip FL Studio |
| `File data proyek...` | tidak ada | Menyalin semua file yang dipakai proyek ke folder pilihan Anda; proyek tetap memakai file-nya sendiri |
| `Proyek FL Studio...` | tidak ada | Sebuah `.flp`, atau paket loop zip dengan semua sample |
| `Set Ableton Live (.als)...` | tidak ada | Set untuk Live 12 atau Live 11 |
| `DAWproject (.dawproject)...` | tidak ada | Proyek untuk Bitwig Studio, Studio One, Cubase, dan aplikasi lain yang membaca DAWproject |
| `Untuk aplikasi lain...` | tidak ada | Satu folder berisi stem, file MIDI, set Live, proyek FL Studio, mixdown, dan README, di-zip kalau Anda mau |
| `Tulang proyek...` | tidak ada | Preset dan skor channel dan efek, dalam sebuah folder |

## Mengekspor ke FL Studio, Ableton Live, dan DAWproject

`.flp` adalah proyek FL Studio 2026. Sampler, clip audio, generator dan efek bawaan FL Studio, plugin pihak ketiga, pattern, Playlist, Mixer, dan otomasi ikut terbawa beserta pengaturannya. Untuk hal-hal yang tidak dimiliki FL Studio, Anda memilih antara `Render ke audio (suaranya sama)` dan `Pakai plugin FL terdekat (tetap bisa diedit, suaranya bisa berbeda)`. Pada pilihan kedua, instrumen yang hanya ada di LYNX dilewati. Modulator yang mengikuti posisi lagu menjadi clip otomasi: LFO yang tersinkron menjadi LFO clip milik FL Studio, dan step, sumber acak, serta makro menjadi titik. Follower, envelope, keytrack, dan velocity dilewati. Sebuah laporan mencantumkan apa yang di-render, diganti, atau dilewati. Rinciannya ada di [Pindahan dari FL Studio](/wiki/coming-from-fl-studio/).

`.als` berisi track MIDI per channel, track audio, grup, return, send, rack dan Drum Rack, plugin VST2 dan VST3 beserta state-nya, marker, serta otomasi volume, pan, dan tempo. Instrumen dan efek bawaan LYNX SHARE tidak dikonversi, tetapi track dan not-nya tetap disimpan. Helix adalah pengecualian: ia menjadi Wavetable milik Live. Otomasi parameter efek dan rute antar insert dibuang. Rinciannya ada di [Pindahan dari Ableton Live](/wiki/coming-from-ableton/).

`.dawproject` berisi track, folder, clip, not, audio beserta penanda warp-nya, otomasi, tempo, marker, mixer dengan send, dan plugin VST3, VST2, dan CLAP beserta state-nya. Instrumen dan efek bawaan LYNX SHARE ditulis sedemikian rupa sehingga LYNX SHARE bisa membukanya lagi. Grid clip, aransemen lain, dan beberapa detail per not dilewati, dan sebuah laporan mencantumkannya.

`File › Simpan salinan sebagai proyek FL Studio Mobile (.flm)...` menulis file `.flm` untuk FL Studio Mobile dan menyalin sample ke folder `<name> Samples` di sebelahnya. Sebelum menyimpan, sebuah jendela mencantumkan apa yang hilang dari salinan, seperti pada `File › Simpan salinan untuk LYNX yang lebih lama...`. File `.flm` mempertahankan not dan pattern (FL Studio Mobile memiliki satu pattern per track), tempo, ketukan per birama, tangga nada dan set akor, level, panning, mute, dan solo mixer serta send ke bus, instrumen milik FL Studio Mobile (MiniSynth, SuperSaw, GMSynth, dan Transistor Bass, serta MiniSynth dan Transistor Bass dari FL Studio), sampler drum sebagai drum kit, Layer sebagai rack dengan beberapa instrumen, setiap efek Pocket (FLM) dengan mix-nya, dan klip audio dengan level, panning, pitch, dan reverse-nya. File ini juga menulis DW Sampler (beserta zonanya) dan 3x Osc, serta klip otomasi untuk level dan panning mixer, efek Pocket (FLM), dan nilai milik DW Sampler dan GMSynth. Instrumen lain (untuk sementara termasuk Slicer dan SoundFont Player milik FL Studio Mobile) mempertahankan notnya di MiniSynth milik FL Studio Mobile, sedangkan efek tanpa modul FLM dan otomasi target lain, seperti kenop milik synth dan plugin pihak ketiga, dibuang; semuanya dicantumkan.

## Baik diketahui

- `Dither` tampil abu-abu untuk MP3, OGG, M4A, dan WAV 32-bit, dan opsi tempo serta marker tampil abu-abu untuk semua format selain WAV.
- Dengan `Pilihan Playlist` dan tanpa seleksi di Playlist, seluruh lagu di-render. Jendela memperingatkan Anda.
- Kalau insert Master di-mute, jendela memperingatkan bahwa file-nya akan senyap.
- `Video (MP4)` di bawah `Simpan juga` hanya muncul saat proyek memiliki video di track yang aktif, dan membutuhkan FFmpeg. Track video Anda ditulis seperti yang ditampilkan jendela video, dengan mix sebagai suaranya: track atas lebih dulu, hitam di tempat yang tidak ada klipnya. Suara dari file video itu sendiri tidak ikut, sama seperti saat LYNX SHARE memutar. Untuk memakainya, klik kanan klipnya dan pilih `Ekstrak suara ke clip audio`. Dengan `Song (Playlist)` video berlanjut sampai akhir klip terakhirnya, tanpa suara setelah musiknya selesai. Video tidak ditulis untuk satu pattern, stem, atau ekspor waktu nyata; jendelanya menyebutkan itu di samping centangnya.
- `Render melalui hardware secara real-time` hanya muncul saat proyek memiliki insert hardware yang aktif. Ekspor itu memakan waktu sepanjang lagunya.
- Over: file 16-bit dan 24-bit serta MP3, OGG, dan M4A memotong setiap sample di atas skala penuh (0 dBFS) menjadi skala penuh, yang bisa terdengar kasar. WAV 32-bit float menyimpan over, jadi bisa diturunkan nanti tanpa kerusakan. Lihat [Headroom dan over](/wiki/mixer/#headroom-and-overs).
- Null test: dua ekspor dari proyek yang sama identik, sample demi sample. Fruity Reeverb 2 menambahkan konstanta 10⁻²⁰ (sekitar −400 dB) di dalam tank-nya agar ekornya tidak memperlambat CPU (bilangan denormal), jadi pada bagian yang senyap, null terhadap render lain bisa menunjukkan sisa sekecil itu. Itu jauh di bawah apa pun yang bisa disimpan sebuah file.
- Render to audio, saat sebuah insert di-bounce menjadi clip audio, diputar sekitar 5 dB lebih keras daripada insert yang digantikannya di versi ini.
- Untuk memindahkan proyek ke komputer lain, `File › Kumpulkan semua dan simpan` menyalin sample dan rekaman dari luar folder proyek ke dalamnya (`File › Selalu kumpulkan dan simpan` melakukannya setiap kali menyimpan), dan `File › Ekspor › Paket loop zip...` memasukkan proyek dan setiap file yang dipakainya ke dalam satu `.zip`.

## Terkait

- [Format file](/wiki/file-formats/)
- [Command line](/wiki/command-line/)
- [Pindahan dari FL Studio](/wiki/coming-from-fl-studio/)
- [Pindahan dari Ableton Live](/wiki/coming-from-ableton/)
- [Mixer](/wiki/mixer/)
