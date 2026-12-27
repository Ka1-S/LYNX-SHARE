---
source: a78af7eb3d
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![Playlist dengan clip di track](/assets/img/playlist.webp)

Playlist adalah tempat pattern menjadi sebuah song. Di track-nya ada tiga jenis clip: clip pattern, clip audio, dan clip otomasi. Tekan `F5` untuk menampilkan atau menyembunyikannya, dan `Enter` untuk memaksimalkan atau memulihkannya.

Transport memiliki dua mode. Mode Pattern memutar pattern saat ini dalam loop. Mode Song memutar Playlist. Tekan `L` untuk berpindah.

## Menaruh pattern di song

1. Tekan `F5` untuk menampilkan Playlist.
2. Di panel Picker, klik sebuah pattern. Picker mencantumkan pattern, audio, dan otomasi proyek, dan yang Anda klik menjadi sumber clip.
3. Tekan `P` untuk Pencil.
4. Klik di sebuah track untuk menaruh clip. Tahan tombol dan seret untuk mengatur posisinya.
5. Tekan `B` untuk Brush dan seret sepanjang track untuk melukis clip yang bersambung ujung ke ujung.
6. Tekan `L` untuk mode Song, lalu `Space` untuk memutar.

File audio bisa diseret dari [Browser](/wiki/browser/) ke Playlist. `Ctrl+V` juga menempelkan file audio atau MIDI yang Anda salin di Explorer, Finder, atau pengelola file Linux, pada playhead di track terpilih (`Ctrl+V pastes files copied in the file manager (LYNX)`, menyala secara bawaan). `File › Impor › Berkas audio...` juga menaruh file di sana.

## Alat

![Toolbar Playlist dengan kotak aransemen, alat-alat, dan kotak snap](/assets/img/wiki/playlist-tools.webp)

Tombol hurufnya bekerja selama piano keyboard ketik (`Ctrl+T`) mati.

| Alat | Tombol | Fungsinya |
|---|---|---|
| Pencil | `P` | Klik menaruh clip dari Picker |
| Brush | `B` | Seret melukis clip ujung ke ujung |
| Eraser | `D` | Klik atau seret untuk menghapus |
| Mute | `T` | Klik atau seret untuk me-mute atau membatalkan mute clip |
| Knife | `C` | Seret garis untuk memotong melintasi clip, klik memotong di titik itu |
| Lasso | `E` | Seret menggambar kotak pilihan. `Shift` menambah, atau mengeluarkan jika clip pertama yang disentuhnya sudah terpilih |
| Zoom | `Z` | Klik memperbesar, seret sebuah rentang untuk memperbesar ke sana, klik kanan memperkecil |
| Listen | `Y` | Klik atau seret untuk memutar dari titik itu |
| Slip | `S` | Seret menggeser isi clip di dalam clip |

## Bekerja dengan clip

- Seret clip untuk memindahkannya. `Shift`+seret membuat salinan.
- Seret ujung clip untuk mengubah ukurannya. Menyeret awalnya memangkas clip sementara isinya tetap di tempat.
- Klik kanan menghapus clip. `Ctrl`+seret memilih. Di Pattern layout `Ctrl`+klik memilih satu clip saja dan `Ctrl+Shift`+klik menambahkannya ke pilihan atau mengeluarkannya, seperti di FL Studio 2026. Clip-launch dan Simple layout tetap memakai `Ctrl`+klik untuk itu.
- Klik dua kali sebuah clip untuk membukanya.
- Tombol di kiri atas clip membuka menu clip (jadikan unik, ganti nama dan warna, cacah, dan untuk audio: pitch, sesuaikan ke tempo, balik).
- Menu clip audio mengikuti tata letak FL Studio dalam dua kolom. Kolom kiri berisi bagian `Clip audio` (`Pratinjau`, `Dibisukan`, `Ganti nama dan warna...`, `Ubah warna...`, `Warna acak`, `Ubah ikon...`, `Pilih channel sumber`, `Pengaturan channel`, `Jadikan unik`, `Pilih semua clip serupa`, `Delete`, `Properti...`) dan bagian `Region` (`Pilih region`, `Cacah`). Kolom kanan berisi `Sample` (`Jadikan unik sebagai sample`, `Edit sample`, `Ekstrak stem dari sample`, `Deteksi tempo`, `Sesuaikan ke tempo`), `Otomasi` (`Otomatiskan › Panning` atau `Volume`, `Crossfade dengan`) dan `Fade` (`Atur ulang fade`). Item milik LYNX SHARE sendiri, seperti `Pisah di sini`, `Balik`, `Normalisasi` dan `Konversi ke MIDI`, ada di bagian akhir, di bawah sebuah garis.
- `Otomatiskan › Panning` atau `Volume` membuat clip otomasi sepanjang clip audio, pada track-nya, untuk pan atau volume penyesuaian Levels channel.
- Tahan `Alt` saat menyeret untuk mengabaikan snap.
- Clip audio memiliki pegangan fade dan gain clip yang bisa Anda seret ke atas atau bawah. Klik kanan pegangan fade untuk menunya, dengan `Buat crossfade`. Klik kanan pegangan gain untuk `Reset gain` dan `Normalisasi`.
- `Shift+M` mengganti Stretch: mengubah ukuran clip audio lalu meregangkan audionya, bukan memotongnya.
- Untuk menahan satu titik audio tetap di tempatnya saat meregangkan, klik kanan tombol STRETCH dan nyalakan `Regangkan dari posisi song (LYNX)`. Letakkan posisi song di dalam clip: sebuah pin menunjukkannya pada strip di bawah judul clip. Seret sebuah ketukan pada strip itu ke garis grid yang kamu mau, di sisi mana pun dari pin, atau putar roda mouse di atasnya.
- Saat zoom cukup dekat hingga clip audio menampilkan sampelnya, garis di tengahnya meredup sehingga gelombangnya terbaca sendiri. `Playlist › Tampilan › Garis tengah di clip audio` juga punya garis FL Studio dan pilihan tanpa garis.
- `Shift+Left` dan `Shift+Right` memindahkan clip terpilih satu langkah snap, `Shift+Up` dan `Shift+Down` satu track. `Alt+Left` dan `Alt+Right` memindahkannya satu piksel layar pada zoom saat ini, tanpa snap. Jika tidak ada clip yang dipilih, semua clip bergeser.
- `Jadikan unik sebagai sample` di menu clip audio memberi clip itu file baru yang berisi apa yang ia putar, dengan pitch, stretch, dan reverse-nya sudah ada di dalam audio.
- Clip audio yang memiliki warp marker menampilkannya sebagai bendera kecil di tepi atasnya. Seret bendera ke samping untuk memindahkan marker.

### Saat Auto-warp memilih tempo yang salah

Auto-warp membaca tempo dari nama file terlebih dahulu (`loop_140bpm.wav`), jika tidak dari audionya. Dari audio saja, ia bisa mendarat di tempo yang berkaitan, bukan tempo yang benar: setengah atau dua kali (70, bukan 140 BPM), atau dua pertiga atau satu setengah kali (shuffle yang terbaca lurus). Clip lalu diputar dua kali lebih cepat, setengah kecepatan, atau tidak sejalan. Untuk memperbaikinya, buka clip di Audio editor (`Edit sample` di menu clip), nyalakan `Marker warp › Tampilkan marker warp` di menunya, lalu klik kanan lajur warp di atas gelombang pada downbeat pertama. Perintah yang sama ada di `Marker warp`:

- `Warp from here (start at … BPM)` melakukan warp lagi, dimulai dari tempo proyek. Jika Anda tahu tempo asli loop, atur tempo proyek ke tempo itu terlebih dahulu.
- `Warp … BPM from here` langsung memasang marker pada tempo proyek, tanpa analisis. Gunakan untuk loop yang dimainkan mengikuti klik.
- `Warp as …-bar loop` menyesuaikan seluruh file dengan sejumlah bar itu. Gunakan untuk loop yang panjangnya tepat 1, 2, 4, atau 8 bar.
- `Setel 1.1.1 di sini` memindahkan awal bar ke marker saat temponya benar tetapi clip mulai bergeser setengah beat.

`Hapus semua marker warp` dan `Ctrl+Z` mengembalikan clip seperti semula.

## Menu Edit dan Select

Menu Playlist memiliki submenu `Edit` dan `Pilih`. `Edit` berisi perintah clip: cut, copy dan paste, `Geser ke kiri`, `Geser ke kanan`, `Geser ke atas`, `Geser ke bawah`, `Jadikan unik`, `Jadikan unik sebagai sample`, `Sisipkan ruang`, `Hapus ruang`, perintah penggabungan, dan opsi fade. `Pilih` memiliki `Pilih menurut sumber terpilih` (`Shift+C`), `Balik pilihan` (`Shift+I`), `Batalkan pilihan` (`Ctrl+D`), clip yang di-mute dan yang tumpang tindih, serta `Laso ajaib`. Dengan `Laso ajaib` menyala, gerakkan mouse melingkar mengelilingi clip, tanpa menekan tombol, untuk memilihnya.

## Track

Di header track, klik memilih, `Ctrl`+klik menambah atau mencabut, `Shift`+klik memilih satu rentang, dan klik kanan membuka menu track. `Shift`+roda mouse menggeser track ke atas atau bawah. Lampu track me-mute-nya (klik) atau men-solo-nya (`Ctrl`+klik atau klik kanan). Seret pembagi di antara dua track untuk mengubah ukuran salah satunya, atau `Shift`+seret untuk mengubah ukuran semuanya.

Seret biasa pada header track memindahkan track ke atas atau ke bawah, bersama grupnya; diseret ke kanan atau ke kiri, track masuk ke atau keluar dari grup. Ini adalah `Menyeret kepala track memindahkan track (LYNX)` di Settings › LYNX extras, menyala secara bawaan. FL Studio tidak melakukan apa pun pada seretan itu, dan dengan ekstra ini mati hanya `Alt`+seret yang memindahkan track. `Alt+Up` dan `Alt+Down` memindahkan track terpilih.

Dengan `Tautkan track Playlist ke track mixer` menyala, mute sebuah track dan sakelar track mixer-nya berjalan bersama: me-mute salah satunya me-mute yang lain, sehingga keduanya selalu menunjukkan status yang sama.

`Tampilan` di menu Playlist memilih apa yang ditampilkan header track: `Tampilkan kontrol pada track audio`, `Tampilkan level pada track audio` dan `Tampilkan level pada track instrumen`.

`Mode track` di menu track menjadikan sebuah track `Belum ditetapkan`, `Track audio`, atau `Track instrumen`, seperti di FL Studio. `Track audio` mencantumkan `Track mixer baru` terlebih dahulu lalu setiap insert mixer menurut nomor dan nama. Pilihan berlaku untuk semua track terpilih. `Track instrumen` memiliki `Gunakan channel yang ada`, `Plugin lainnya...`, dan daftar instrumen Channel rack.

Tanda `+` di kiri atas header track membuka pilihan yang sama untuk track baru: `Tambah track audio`, `Plugin lainnya...`, dan instrumen. Klik kanan pada `+` langsung menambahkan track audio.

## Pattern Blocks

Dengan `Blok pattern (proyek saat ini)` menyala di menu Playlist, sebuah bagian di bawah track berisi satu baris untuk tiap pattern. Di sana, Pencil menaruh satu blok dan menyeretnya di sepanjang barisnya, Brush melukis blok, dan Eraser menghapusnya. Klik kanan menghapus dengan alat apa pun.

## Penggaris, loop, dan marker

- Klik penggaris untuk mengatur posisi song.
- Seret dengan klik kanan, `Ctrl`+seret, atau klik-dua-kali-lalu-seret di penggaris untuk membuat pilihan waktu, yang sekaligus menjadi loop. `Shift`+seret memindahkannya.
- `Ctrl+Ins` menyisipkan sepanjang pilihan waktu di semua track, `Ctrl+Del` menghapusnya.
- `Alt+T` menambahkan marker. Klik sebuah marker untuk melompat ke sana.
- `Ctrl`+roda mouse untuk zoom, `Alt`+roda mouse mengubah tinggi track.
- Strip di atas penggaris menampilkan seluruh lagu. Seret untuk menggulir, atau seret tepi jendelanya untuk zoom. Klik biasa di sana tidak melakukan apa-apa, jadi klik yang ditujukan ke penggaris tidak bisa menggeser tampilan.

### Marker file di clip audio

File WAV bisa membawa marker yang dimasukkan program lain, seperti cue point, region bernama, sebuah loop, dan informasi tempo. LYNX SHARE membacanya kalau file-nya berakhiran `.wav`:

- **Cue point** tampil sebagai bendera kecil di bagian atas clip audio dengan garis tipis menurun di clip: oranye untuk marker, biru untuk awal sebuah region, dan biru lebih gelap untuk akhirnya. Namanya diambil dari file. Arahkan kursor ke sebuah bendera dan bar hint menyebut namanya.
- **Region** adalah cue point dengan panjang. Klik kanan clip dan buka `Region › Pilih region`: daftarnya berisi `Penuh` dan setiap cue point menurut namanya, dan memilih salah satu akan memilih bagian clip itu.
- `Salin marker file ke Playlist` di menu clip menambahkan marker file ke marker milik Playlist (`Alt+T` menambah satu secara manual).
- **Loop** file (yang pertama di chunk `smpl`-nya) menjadi loop sample. Informasi **tempo**-nya (beat `acid`) dan jumlah slice FL juga dibaca.

Saat Anda mengekspor WAV, kotak `Informasi tempo`, `Marker loop` dan `Marker playlist` di jendela ekspor menuliskannya kembali ke file: marker Playlist sebagai cue point beserta namanya, loop, dan tempo. Lihat [Ekspor](/wiki/exporting/).

Yang tidak dibaca: marker pada jenis file lain (AIFF, FLAC, MP3 dan sebagainya), pada file WAV yang namanya tidak berakhiran `.wav`, atau pada file WAV 64-bit (RF64); serta data broadcast time reference dan `iXML`. File seperti itu tetap diputar, tetapi tanpa marker-nya.

## Otomasi

Klik kanan knob atau fader dan pilih `Buat clip otomasi`. Clip muncul di Playlist. Dengan Pencil, seret titik-titiknya, dan klik di kurva untuk menambah satu titik. Automation lane di bawah track bersifat opsional dan mati secara bawaan. Lihat [Otomasi](/wiki/automation/).

Klik kanan sebuah titik untuk menunya. Daftar `Mode`-nya berisi 13 mode kurva FL Studio untuk segmen yang berakhir di titik itu: `Halus`, `Hold`, tiga kurva tunggal, tiga kurva ganda, `Setengah sine`, `Tangga`, `Tangga halus`, `Pulse` dan `Gelombang`. Titik baru memakai mode yang terakhir dipakai. Mode dibaca dari dan ditulis ke file .flp.

## Aransemen

Kotak aransemen di toolbar berpindah antar aransemen. Sebuah proyek bisa memiliki beberapa.

## Tombol

| Perintah | Tombol | Fungsinya |
|---|---|---|
| Pilih semua | `Ctrl+A` | Memilih setiap clip |
| Salin, potong, tempel | `Ctrl+C` / `Ctrl+X` / `Ctrl+V` | Menyalin, memotong, atau menempel clip |
| Duplikat | `Ctrl+B` | Menduplikasi pilihan |
| Hapus | `Del` | Menghapus clip terpilih |
| Ripple delete | `Shift+Del` | Menghapus clip terpilih dan menutup celahnya |
| Ripple editing | `Shift+S` | Menyalakan atau mematikan ripple editing |
| Mute, batalkan mute | `Alt+M` / `Shift+Alt+M` | Me-mute atau membatalkan mute clip terpilih |
| Menggeser clip | `Shift+Left` / `Shift+Right` | Memindahkan clip terpilih satu langkah snap |
| Menggeser ke track lain | `Shift+Up` / `Shift+Down` | Memindahkan clip terpilih satu track |
| Menggeser halus clip | `Alt+Left` / `Alt+Right` | Memindahkan clip terpilih satu piksel layar, tanpa snap |
| Memindahkan track | `Alt+Up` / `Alt+Down` | Memindahkan track terpilih ke atas atau ke bawah |
| Iris | `Ins` | Mengiris clip di bawah mouse pada garis grid terdekat |
| Jadikan unik | `Ctrl+Shift+V` | Menjadikan clip terpilih unik |
| Gabungkan | `Ctrl+G` | Menggabungkan clip pattern |
| Stretch | `Shift+M` | Mengganti Stretch untuk mengubah ukuran clip audio |
| Sisipkan waktu | `Ctrl+Ins` | Menyisipkan sepanjang pilihan waktu di semua track |
| Hapus waktu | `Ctrl+Del` | Menghapus pilihan waktu di semua track |
| Tambah marker | `Alt+T` | Menambahkan marker |
| Zoom | `PageUp` / `PageDown` | Memperbesar atau memperkecil |
| Zoom agar pas | `Shift+4` | Zoom untuk menampilkan semuanya |
| Maksimalkan | `Enter` | Memaksimalkan atau memulihkan Playlist |

## Perlu diketahui

- Playlist hanya terdengar dalam mode Song. Dalam mode Pattern, `Space` memutar pattern saat ini, apa pun yang ada di track.
- `Tampilan › Tata letak › Peluncuran clip (Ableton Live)` menambahkan grid clip dan scene di samping Playlist. Ini opsional. Lihat [Tata letak](/wiki/layouts/).
- Jika beberapa clip otomasi saling tumpang tindih pada satu kontrol, pilihan clip mana yang diputar bisa berbeda dari FL Studio (catatan rilis 0.1.25).
- Seperti di FL Studio, sebuah pattern dimainkan dari satu clip pada satu waktu. Saat clip pattern yang sama berikutnya dimulai, di track mana pun, clip sebelumnya tidak memulai not lagi dari situ. Clip dari pattern berbeda diputar bersamaan. Ini berlaku di proyek baru dan proyek FL Studio. Proyek .lynx yang disimpan sebelum 0.1.27 tetap memutar setiap clip secara penuh.
- Tempo yang digeser oleh kontroler MIDI yang tertaut tidak mengubah ukuran clip audio.
- Di Linux, video membutuhkan FFmpeg.

## Terkait

- [Channel rack](/wiki/channel-rack/)
- [Otomasi](/wiki/automation/)
- [Merekam](/wiki/recording/)
- [Ekspor](/wiki/exporting/)
- [Tata letak](/wiki/layouts/)
- [Mode stretch dan warp](/wiki/stretch-and-warp-modes/)
