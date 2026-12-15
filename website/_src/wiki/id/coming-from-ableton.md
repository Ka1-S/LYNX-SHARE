---
source: 87922c9b71
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![Clip-launch layout: grid clip dengan scene di samping Playlist](/assets/img/cliplaunch.webp)

LYNX SHARE dimulai dalam Pattern layout: Channel rack, pattern, dan Playlist. Clip-launch layout bersifat opsional dan menambahkan grid clip dengan scene di samping Playlist. LYNX SHARE membaca dan menulis set `.als`. Program ini tidak berafiliasi dengan Ableton.

Halaman ini juga untuk pengguna Bitwig Studio: grid clip bekerja dengan cara yang sama, dan file DAWproject (`.dawproject`) dari Bitwig dibuka dengan `File › Buka...` serta ditulis oleh `File › Ekspor › DAWproject (.dawproject)...`.

## Langkah pertamamu

1. **Pilih layout.** Saat LYNX SHARE pertama kali dijalankan, sebuah kartu sambutan menanyakan dari mana kamu datang. Klik `Ableton Live atau Bitwig`: Clip-launch layout terbuka. Nanti, `Tampilan › Gaya tata letak › Alur kerja peluncuran clip` beralih ke sana kapan saja.
2. **Isi sebuah slot.** Seret sample atau pattern dari Browser ke sebuah slot, atau klik kanan slot kosong dan pilih `Taruh pattern di sini`.
3. **Luncurkan.** Klik segitiga di kiri sebuah clip, atau segitiga sebuah scene di kolom `Scene` untuk meluncurkan seluruh barisnya. Atau buka salah satu set `.als`-mu (di bawah).

Yang berbeda dari Live:

- Playlist adalah arransemennya, dan track-nya adalah kolom-kolom grid. Track yang sudah meluncurkan clip tetap di grid sampai kamu menekan `Kembali ke Playlist`.
- Di luar grid, tombolnya mengikuti FL Studio. `Ctrl+Z` membatalkan satu langkah, dan jika ditekan lagi akan mengulanginya.
- Hanya sebagian device bawaan Live yang dikonversi (lihat Perlu diketahui). Plugin pihak ketiga ikut dengan statusnya.
- Pattern layout, cara kerja FL Studio dengan Channel rack dan pattern, bekerja di proyek yang sama.

## Membuka set Live

1. Pilih `File › Buka...` (`Ctrl+O`) dan pilih file `.als`. Set yang disimpan Live 11 dan Live 12 bisa dibaca.
2. Pilih `Tampilan › Gaya tata letak › Alur kerja peluncuran clip` untuk bekerja dengan grid clip, tempat clip Session dan scene dari set itu ditaruh.
3. Pakai sakelar `Grid / Both / Song` di bilah judul Playlist untuk menampilkan grid, Playlist, atau keduanya.
4. Pilih `File › Simpan`. Program menanyakan tempat menulis file `.lynx`. File `.als` tidak diubah.

`Tampilan › Gaya tata letak › Alur kerja pattern (bawaan)` kembali ke semula. Pilihan yang sama ada di `Opsi › Pengaturan umum...`. Pattern dan Channel rack tetap tersedia di kedua layout.

## Padanannya

| Di Live | Di LYNX SHARE |
|---|---|
| Session view | Grid clip pada Clip-launch layout |
| Arrangement view | Playlist |
| Track | Track Playlist, yang menjadi kolom grid clip |
| Scene | Scene, baris-baris grid clip. Sebuah scene bisa mengatur tempo saat diluncurkan |
| Launch quantization | `Global`, `Tidak ada`, 8 bar sampai 1 bar, atau nilai not dari 1/2 sampai 1/32, per clip jika kamu mau |
| Launch mode | `Pemicu`, `Gate`, `Alih` dan `Ulang` |
| Follow action | Action A dan Action B dengan peluang masing-masing |
| Tombol stop clip | Slot kosong bisa punya tombol stop |
| Back to Arrangement | `Kembali ke Playlist` |
| Warp mode | `Beat`, `Nada`, `Tekstur`, `Re-Pitch`, `Kompleks` dan `Complex Pro` di tampilan clip Clip-launch layout; lihat [Mode stretch dan warp](/wiki/stretch-and-warp-modes/) |
| Simpler, Sampler, dan drum rack | Sampler LYNX SHARE |
| Set `.als` | File proyek `.lynx` |

## Grid clip

Sebuah slot berisi clip pattern atau clip audio.

- Satu track memainkan satu clip pada satu waktu. Clip yang diluncurkan menggantikan clip yang sedang diputar.
- Peluncuran menunggu step berikutnya dari launch quantization.
- `Legato` memulai clip baru pada posisi yang sudah dicapai clip yang digantikan. `Loop` diatur per clip.
- Scene bisa disisipkan, dihapus, dan diganti namanya.
- Track yang telah meluncurkan clip tetap senyap di Playlist sampai kamu menekan `Kembali ke Playlist`. Sebuah opsi mengembalikan track saat transport berhenti.

Follow action berjalan setelah sejumlah bar atau putaran clip. Aksinya adalah `Tanpa aksi`, `Stop`, `Putar lagi`, `Sebelumnya`, `Berikutnya`, `Pertama`, `Terakhir`, `Mana saja` dan `Lainnya`. Sebuah sakelar menyalakan atau mematikan follow action untuk seluruh grid.

Pilih beberapa clip dan pilih `Buat rantai aksi lanjutan` di menunya (`Ctrl+Shift+Enter`), seperti di Live: setiap clip diputar sekali lalu lanjut ke berikutnya, dan yang terakhir melompat kembali ke yang pertama. Audio yang dijatuhkan ke grid atau Playlist Clip-launch layout diwarp ke tempo proyek (`Audio yang dijatuhkan di tata letak Clip-launch mengikuti tempo` di LYNX extras).

## Yang diimpor dari file .als

- Track MIDI, audio, grup, dan return, tempo, birama, locator, loop, pengaturan mixer (volume, pan, mute, solo, send) beserta otomasinya.
- Plugin VST2 dan VST3 beserta state-nya, jika plugin yang sama terinstal. Lihat [Plugin pihak ketiga](/wiki/plugins/).
- Clip Session dan scene, ke dalam grid clip, beserta launch mode, quantization, legato, loop, follow action, dan tombol stop-nya. Untuk menaruhnya di Playlist saja, satu bagian per scene, ubah `Clip sesi dari set Live` di `Opsi › Pengaturan umum...`.
- Envelope clip MIDI (otomasi clip milik Live), sebagai jalur event dari pattern clip itu. Envelope device yang tidak dikonversi dicantumkan di laporan.
- Not di luar batas clip. Clip yang diputar sekali menyimpannya, sehingga not itu kembali saat kamu memindahkan batasnya dan saat set diekspor lagi.
- Warp marker.

## Mengekspor file .als

1. Pilih `File › Ekspor › Set Ableton Live (.als)...`.
2. Di bawah `Simpan untuk`, pilih `Live 12` atau `Live 11 (juga terbuka di Live 12)`.
3. Di bawah `Sample`, salin ke folder proyek set itu atau rujuk di lokasi aslinya.
4. Pilih folder. Set disimpan sebagai `<name> Project/<name>.als`.

| Ditulis | Tidak ditulis |
|---|---|
| Satu track MIDI per channel, dengan not-nya sebagai clip MIDI | Instrumen dan efek milik LYNX SHARE sendiri, kecuali Helix, yang menjadi Wavetable. Track dan not-nya tetap disimpan |
| Track audio dengan stretch, transpose, gain, fade, dan warp mode | Otomasi parameter efek |
| Grup, return, dan send | Rute dari insert ke insert |
| Plugin VST2 dan VST3 beserta state-nya | |
| Marker, serta otomasi volume, pan, dan tempo | |
| Envelope clip MIDI untuk volume, pan, dan send track | |
| Grid clip, sebagai clip Session dan scene, rack dan Drum Rack | |

Laporan setelah ekspor mencantumkan apa yang tidak ikut ditulis.

## Device Live dan jadi apa mereka

Saat kamu membuka set `.als`, setiap device Live dicari di tabel ini. Pengaturan dan otomasi device ikut terbawa jika tabel menyebutkannya; laporan impor mencantumkan apa pun yang tidak ikut.

| Device Live | Menjadi apa di LYNX SHARE |
|---|---|
| Simpler, Sampler | Channel Sampler, dengan zona, envelope, filter, dan loop-nya |
| Drum Rack, Instrument Rack, Audio Effect Rack | Drum Rack, Instrument Rack, dan Audio Effect Rack, dengan rantai dan makro |
| Operator | Tetra |
| Wavetable | Helix |
| Meld | Braid |
| Drift | Synth bawaan |
| EQ Eight | Facet EQ |
| EQ Three | Prism Multiband (3 band) |
| Channel EQ | EQ |
| Utility | Utility |
| Delay, Echo | Echoform |
| Grain Delay | Echoform dalam mode Pitch |
| Reverb | Atrium |
| Hybrid Reverb | Audio Effect Rack yang dibangun dari Atrium (Halo untuk Shimmer), Fruity Convolver, Facet EQ, dan Utility |
| Compressor | Crest Compressor (Sentry Gate dalam mode Expand) |
| Glue Compressor | Crest Compressor, gaya Bus |
| Multiband Dynamics | Prism Multiband |
| Limiter | Apex Limiter |
| Gate | Sentry Gate |
| Saturator | Ember Saturator |
| Overdrive | Distortion |
| Amp | Fret Channel (perkiraan) |
| Cabinet | Facet EQ (perkiraan) |
| Pedal, Dynamic Tube | Ember Saturator (perkiraan) |
| Drum Buss | Anvil Bus |
| Roar | Audio Effect Rack yang dibangun dari Ember Saturator atau Lo-fi, Filter, Facet EQ, Crest Compressor, dan Utility |
| Auto Filter, Auto Filter Legacy | Filter, dengan Peak Controller untuk LFO atau envelope follower-nya |
| Chorus-Ensemble, Chorus Legacy | Chorus |
| Auto Pan-Tremolo | Auto-pan (perkiraan) |
| Auto Pan Legacy | Auto-pan, saat dipakai sebagai panner |
| Phaser-Flanger | Fruity Phaser, Fruity Flanger atau Orbit (Doubler), sesuai mode-nya |
| Spectrum | Wave Candy |
| Redux | Lo-fi |
| Erosion, Erosion Legacy | Corrode |
| Vinyl Distortion | Platter |
| Corpus | Soundboard |
| Spectral Time | Timeprism |
| Spectral Resonator | Harmonia |
| Looper | Edison kosong, atau Utility yang di-mute |
| Arpeggiator | Arpeggiator channel |
| Chord, Pitch, Velocity, Note Length | Ditulis ke dalam not clip |
| MIDI Effect Rack | Device-nya seperti di track, atau ditulis ke dalam not |
| Plugin VST, VST3 dan AU | Plugin yang sama, dengan state tersimpannya |

Device Live ini belum punya padanan. Mereka dibuang, dan laporan impor mencantumkannya: Analog, Electric, Tension, Collision, Impulse, Drum Sampler, External Instrument, Beat Repeat, Vocoder, Auto Shift, Shifter, Resonators, Redux Legacy, Filter Delay, Tuner, External Audio Effect, Phaser, Flanger dan Frequency Shifter versi lama, efek MIDI Scale, Random, dan CC Control, serta device Max for Live. Instrumen yang dibuang meninggalkan track-nya dengan Synth bawaan, jadi not-nya tetap berbunyi.

## Perlu diketahui

- Banyak device bawaan Live masuk sebagai milik LYNX SHARE sendiri, beserta pengaturan dan otomasinya: EQ Eight, EQ Three, Channel EQ, Compressor, Glue Compressor, Multiband Dynamics, Limiter, Gate, Utility, Reverb, Hybrid Reverb, Delay, Echo, Grain Delay, Auto Filter, Saturator, Overdrive, Roar, Erosion, Vinyl Distortion, Corpus, Chorus-Ensemble, Redux, Auto Pan, Drum Buss, Spectral Time, Spectral Resonator, Looper, Simpler, Sampler, Drift, Operator, Wavetable, dan Meld, serta, secara perkiraan, Amp, Cabinet, Pedal, Dynamic Tube, Auto Pan-Tremolo, dan Phaser-Flanger. Sisanya dibuang dan dicantumkan di laporan impor.
- Instrument Rack dan Audio Effect Rack masuk beserta rantai, zona, dan makronya, dan Drum Rack menjadi Drum Rack milik LYNX SHARE. Arpeggiator milik Live menjadi arpeggiator channel. Pitch, Velocity, Chord, Note Length, dan MIDI Effect Rack ditulis ke dalam not.
- Laporan impor mencantumkan apa yang tidak ikut diimpor.
- Di Device View, sebuah rack menampilkan device dari rantainya secara inline, dan mode Macro Map (tombol `Map` pada rack) memberikan parameter device ke sebuah makro, seperti di Live.
- Mixer Session punya sakelar Solo / Cue milik Live, dengan `Cue Out` untuk headphone-mu dan `Volume cue`.
- Live memangkas clip audio yang saling tumpang tindih dalam set yang diekspor.
- Warp marker dari set Live dipertahankan saat impor dan ditulis kembali saat ekspor.

## Terkait

- [Playlist](/wiki/playlist/)
- [Tata letak](/wiki/layouts/)
- [Mengimpor proyek](/wiki/importing-projects/)
- [Format file](/wiki/file-formats/)
- [Dua alur kerja dalam satu program](/why/#workflows)
- [Belajar: tutorial](/learn/)
