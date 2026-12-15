---
source: 39fa82e8c1
---
![Browser di sisi kiri dengan tiga tab, kotak pencarian, pohon folder, dan strip pratinjau](/assets/img/wiki/browser-tree.webp)

Browser menampilkan folder sample Anda, isi proyek saat ini, dan plugin yang dikenal LYNX SHARE. Tekan `Alt+F8` untuk menampilkan atau menyembunyikannya. `F8` saja membuka pemilih plugin, tampilan layar penuh terpisah berisi semua instrumen dan efek.

## Memuat sample ke proyek

1. Tekan `Alt+F8` untuk menampilkan Browser.
2. Di tab `SEMUA`, klik sebuah folder untuk membukanya.
3. Klik file audio untuk mendengarnya. `Up` dan `Down` berpindah antar file dan memainkan pratinjau masing-masing.
4. Seret file itu ke [Channel Rack](/wiki/channel-rack/) untuk mendapatkan channel baru berisi sample tersebut, atau klik kanan file itu dan pilih `Buka di channel baru`.
5. Atau seret file ke [Playlist](/wiki/playlist/) untuk mendapatkan clip audio.

## Tab

| Tab | Isi |
|---|---|
| SEMUA | Proyek saat ini, Database plugin, dan semua folder sample |
| PROYEK | Hanya yang dipakai proyek saat ini: pattern, efek, generator, otomasi, file audio |
| BERBINTANG | File dan folder yang Anda beri bintang (klik kanan, lalu `Berbintang`) |

## Menelusuri dan mempratinjau

- Klik folder untuk membuka atau menutupnya. Klik kanan untuk membuka menu (ciutkan semua, tampilkan di pengelola file).
- Klik file audio untuk mendengarnya. Strip pratinjau di bawah daftar menampilkan bentuk gelombangnya. Klik strip itu untuk mendengar file sekali lagi, atau seret dari strip itu seolah-olah Anda menyeret filenya.
- Panel di atas strip pratinjau menampilkan tanggal, ukuran, dan lokasi file yang dipilih.
- Setiap file audio yang bisa dimuat LYNX SHARE tercantum: WAV, AIFF, FLAC, OGG, Opus, audio WebM / Matroska, MP3, WavPack, M4A, dan AAC. Filter `Audio` dan menu Jenis file memakai daftar yang sama.

## Memakai sample

| Aksi | Hasilnya |
|---|---|
| Klik dua kali | Memainkan pratinjau file lagi, seperti di FL Studio. Dengan ekstra LYNX `Klik ganda sample di Browser untuk menambahkannya ke channel baru (LYNX)`, dan selalu di tata letak Clip-launch, klik dua kali menambahkan channel baru berisi sample |
| Klik kanan › `Buka di channel baru` | Channel baru berisi sample |
| Seret ke Channel Rack | Channel baru, atau lepaskan di sebuah baris untuk memuatnya di sana |
| Seret ke Playlist | Clip audio |
| `Enter` | Memuat file ke channel yang dipilih |
| `Shift+Up` / `Shift+Down` | Pindah ke file sebelumnya atau berikutnya dan memuatnya ke channel yang dipilih |

Yang terakhir memungkinkan Anda mendengarkan berbagai sample langsung di tempat selagi pattern diputar.

Menu klik kanan sebuah sample juga memiliki `Kirim ke Playlist sebagai clip audio`, `Buka di channel Sampler baru`, `Buka di channel Fruity Granulizer baru`, `Buka di channel Fruity Slicer baru`, `Buka di channel Slicex baru`, dan `Analyse sample...` (di bawah).

## Jenis file lain

- **Proyek**: klik dua kali untuk membukanya.
- **File MIDI**: klik dua kali untuk membukanya sebagai proyek.
- **SoundFont atau SFZ**: klik untuk mempratinjau, klik dua kali untuk membuat channel LYNX Soundfont (atau memuatnya ke channel yang dipilih). Untuk `.sf2` atau `.sf3`, klik kanan › `Buka di DirectWave` membuka preset sebagai channel DirectWave baru, dan `Kirim ke DirectWave terpilih` memuatnya ke channel DirectWave yang dipilih.
- **Instrumen DirectWave, GigaStudio, atau Kontakt** (`.dwp`, `.dwb`, `.gig`, `.nki` yang tidak terproteksi): klik dua kali, atau klik kanan › `Buka di channel baru`, membuat channel DirectWave dengan instrumen itu, dan `Kirim ke channel terpilih` memuatnya ke channel DirectWave yang dipilih. File `.gig` dengan beberapa instrumen menanyakan instrumen mana yang dipakai. Library Kontakt yang terproteksi ditolak.
- **Preset Mixer**: klik dua kali untuk memuatnya ke insert Mixer yang dipilih, atau seret ke sebuah insert.
- **Preset efek**: seret ke insert Mixer.

## Database plugin

Entri Database plugin mencantumkan instrumen dan efek bawaan LYNX SHARE serta plugin yang terinstal. `Shift+F8` langsung menuju ke sana.

- Klik dua kali sebuah instrumen untuk menambahkannya sebagai channel baru, atau seret ke Channel Rack.
- Klik dua kali sebuah efek untuk menambahkannya ke insert [Mixer](/wiki/mixer/) yang dipilih, atau seret ke sebuah insert atau slot efek.
- Klik kanan sebuah plugin dan pilih `Ganti nama...` untuk mengganti namanya. Secara bawaan ini tidak memiliki tombol: `F2` adalah tombol FL Studio untuk hasil pencarian sebelumnya.
- Klik kanan sebuah plugin dan pilih `Pindahkan ke folder` untuk menyortir plugin ke dalam folder. Menu slot Mixer dan menu tambah Channel Rack lalu mencantumkan setiap folder teratas.

## Menganalisis sample

![Panel Analisis sampel: tempo, kunci nada, panjang dalam bar, dan kenyaringan sebuah loop, dengan tombol untuk memakainya di proyek](/assets/img/wiki/analyse-sample.webp)

`Alat › Analyse sample...` membuka panel yang membaca sebuah file audio dan memberi tahu cara memakainya di proyek. Panel ini juga terbuka dari menu klik kanan sebuah sample di Browser, menu clip audio di Playlist, menu channel di Channel Rack, dan tombol `Analisis` pada unduhan terbaru. Jatuhkan file atau tautan ke panel, atau klik `Buka file...`.

| Baris | Yang ditampilkan |
|---|---|
| `Tempo` | Tempo dalam BPM dan seberapa yakin pembacaannya, dari data tempo file, namanya, atau audionya. ÷2 dan ×2 memperbaiki pembacaan yang setengah atau dua kali lipat kecepatan |
| `Kunci nada` | Kunci nada beserta kode Camelot dan kunci relatifnya, serta kunci dan skala yang diatur di NewTone atau Auto-Tune |
| `Panjang` | Panjang dalam bar pada tempo proyek dan pada tempo file itu sendiri |
| `Loudness` | Loudness terintegrasi (LUFS) dan true peak |

- `Gunakan di proyek` mengatur tempo dan kunci nada proyek mengikuti sample (yang dicentang; satu langkah urungkan untuk masing-masing).
- `Sesuaikan dengan tempo proyek` mewarp clip ke tempo proyek pada pitch-nya sendiri (Auto-warp). File lebih dulu ditambahkan ke Playlist.
- Seret bentuk gelombang ke Playlist atau Channel Rack, atau pakai `Kirim ke Playlist`, `Edit di editor audio...`, `Catatan...` (Convert to MIDI) dan, untuk clip Playlist, `Stem...`.

Analisis berjalan di latar belakang dan diingat untuk setiap file, jadi membukanya lagi langsung menampilkan nilainya.

## Unduhan terbaru

Entri `Unduhan terbaru`, setelah Database plugin, mencantumkan file audio yang masuk ke folder Unduhan dalam 30 hari terakhir, yang terbaru lebih dulu, serta file yang disimpan oleh `Ambil audio dari tautan...`. Unduhan yang belum selesai tidak ditampilkan. Arahkan ke sebuah file dan klik `Analisis` untuk membukanya di panel analisis.

Folder itu baru dipantau setelah Anda membuka entri ini untuk pertama kali, dengan notifikasi perubahan dari sistem. Saat file audio baru masuk, sebuah pemberitahuan menawarkan untuk menganalisisnya. Klik kanan entri ini untuk `Buka folder Unduhan`, `Buka folder Downloaded LYNX`, `Ambil audio dari tautan...`, dan `Hide Recent downloads (Settings › LYNX extras)`. Sakelarnya adalah `Unduhan terbaru di Browser (LYNX)` di Ekstra LYNX, menyala secara bawaan.

## Mengambil audio dari tautan

`Alat › Ambil audio dari tautan...`, kolom `Ambil dari tautan` di panel analisis, atau tautan yang dijatuhkan ke panel menyimpan file dari web di `Documents/LYNX/Downloaded`, mencantumkannya di Unduhan terbaru, dan menganalisisnya.

- Yang diterima adalah tautan langsung ke file audio (`.wav`, `.mp3`, `.flac`, `.ogg`, `.m4a` dan jenis audio lainnya) serta item Internet Archive, tempat ia memilih file audio asli pertama dari item itu.
- Yang lain ditolak: unduh dengan browser-mu, lalu LYNX SHARE mencantumkannya di Unduhan terbaru.
- File yang ternyata bukan audio dihapus. Tidak ada yang diambil dalam mode offline, dan tidak ada yang ditimpa.

Ambil dan pakai hanya audio yang Anda memiliki haknya: Anda bertanggung jawab atasnya dan atas kepatuhan pada ketentuan situs.

## Tab PROYEK

Pattern yang tercantum di sini bisa diklik untuk menjadikannya pattern saat ini, diklik dua kali untuk membukanya di [Piano Roll](/wiki/piano-roll/), atau diseret ke Playlist. Bagian proyek saat ini juga mencantumkan riwayat urungkan: klik sebuah langkah untuk kembali ke sana.

## Pencarian

Tekan `Ctrl+F` untuk menaruh kursor di kotak pencarian. Pencarian mencakup folder yang dipilih (atau semua folder) beserta isi di bawahnya. Di tab PROYEK, pencarian mencakup item proyek.

Semua kata harus cocok. Kotak ini juga menerima `OR`, tanda minus untuk mengecualikan kata, dan wildcard `*`:

```
kick -loop
snare OR clap
hat*.wav
```

Folder diindeks di latar belakang. `Segarkan indeks pencarian` di menu Browser membangun ulang indeks.

## Folder milik Anda sendiri

Pakai `Tambah folder` di daftar folder Browser untuk menambahkan folder berisi sample, proyek, atau SoundFont. Folder pencarian ada di `Opsi › Pengaturan file (folder pencarian)`.

## Tombol

Tombol panah, `Enter`, `F2`, dan `F3` hanya bekerja jika Browser sedang fokus.

| Perintah | Tombol | Hasilnya |
|---|---|---|
| Tampilkan Browser | `Alt+F8` | Menampilkan atau menyembunyikan Browser |
| Pemilih plugin | `F8` | Membuka pemilih plugin layar penuh |
| Database plugin | `Shift+F8` | Langsung ke entri Database plugin |
| Cari | `Ctrl+F` | Menaruh kursor di kotak pencarian |
| Pindah dan pratinjau | `Up` / `Down` | Memilih file sebelumnya atau berikutnya dan memutarnya |
| Tutup folder | `Left` | Menutup folder atau naik ke folder induknya |
| Buka folder | `Right` | Membuka folder |
| Muat | `Enter` | Memuat file ke channel yang dipilih |
| Pindah dan muat | `Shift+Up` / `Shift+Down` | Pindah ke file sebelumnya atau berikutnya dan memuatnya ke channel yang dipilih |
| Hasil pencarian sebelumnya | `F2` / `Shift+F3` | Memilih item sebelumnya yang cocok dengan pencarian |
| Hasil pencarian berikutnya | `F3` | Memilih item berikutnya yang cocok dengan pencarian |
| Ciutkan struktur | `Ctrl+Up` | Menutup semua folder |

## Perlu diketahui

- Menghapus folder dari daftar tidak menghapusnya dari disk.
- `F8` dan `Alt+F8` berbeda. `F8` adalah pemilih plugin, `Alt+F8` adalah Browser.
- Hasil pencarian berasal dari indeks yang dibangun di latar belakang. `Segarkan indeks pencarian` di menu Browser membangunnya ulang.
- `Enter` memuat file ke channel yang dipilih. Klik dua kali pada sample hanya memainkan pratinjaunya, kecuali ekstra LYNX `Klik ganda sample di Browser untuk menambahkannya ke channel baru (LYNX)` menyala (tata letak Clip-launch selalu menambahkannya).

## Terkait

- [Channel Rack](/wiki/channel-rack/)
- [Plugin pihak ketiga](/wiki/plugins/)
- [Format file](/wiki/file-formats/)
- [Urungkan dan riwayat](/wiki/undo-history/)
- [Instrumen dan efek](/instruments-and-effects/)
