---
source: a2d7cec7b3
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![Piano roll](/assets/img/pianoroll.webp)

Piano roll menampilkan not dari satu channel di pattern saat ini, dengan keyboard di kiri dan jalur nilai per not di bagian bawah. Tekan `F7` untuk menampilkan atau menyembunyikannya, atau pilih `Piano Roll` di menu channel di [Channel rack](/wiki/channel-rack/).

Kotak channel di toolbar memilih channel mana yang kamu edit. Channel yang punya not di pattern ini diberi tanda. Roda di atas kotak itu berpindah antar channel yang punya not, `Ctrl`+roda melewati semuanya.

## Menulis beberapa not

1. Di Channel rack, klik kanan nama channel dan pilih `Piano Roll`.
2. Tekan `P` untuk Pensil.
3. Klik di grid untuk menambah not. Tahan tombolnya dan seret untuk mengatur posisinya.
4. Seret ujung not untuk memanjangkan atau memendekkannya.
5. Klik kanan sebuah not untuk menghapusnya.
6. Tekan `Space` untuk mendengar pattern.

## Alat

![Toolbar Piano roll dengan kotak channel, alat, dan kotak snap](/assets/img/wiki/pianoroll-tools.webp)

Setiap alat punya tombol huruf. Huruf-huruf itu berfungsi saat piano keyboard ketik (`Ctrl+T`) mati.

| Alat | Tombol | Fungsinya |
|---|---|---|
| Pensil | `P` | Klik menambah not, seret mengatur posisinya |
| Kuas | `B` | Seret melukis deretan not. Dengan `Shift`, satu per satu |
| Kuas drum | `N` | Satu pukulan per sel grid pada tuts di bawah mouse |
| Penghapus | `D` | Klik atau seret untuk menghapus |
| Mute | `T` | Klik atau seret untuk me-mute atau meng-unmute not |
| Pisau | `C` | Seret garis untuk memotong melintasi not, klik memotong di titik itu |
| Laso | `E` | Seret menggambar kotak seleksi. `Shift` menambah, atau mengeluarkan jika not pertama yang disentuhnya sudah terpilih |
| Zoom | `Z` | Klik memperbesar, seret sebuah rentang untuk zoom ke sana, klik kanan memperkecil |
| Dengarkan | `Y` | Klik atau seret memainkan not di bawah kursor |

## Bekerja dengan not

- Seret sebuah not untuk memindahkannya. `Shift`+seret membuat salinan.
- Seret ujung not untuk mengubah ukurannya. Awalnya juga bisa diseret, dengan ujung akhir tetap di tempatnya.
- Klik kanan menghapus not, di alat apa pun.
- Klik dua kali sebuah not untuk membuka propertinya.
- `Alt`+roda di atas not mengubah velocity-nya.
- `Ctrl`+seret untuk memilih. `Ctrl`+klik memilih satu not saja, dan `Ctrl+Shift`+klik menambahkannya ke seleksi atau mengeluarkannya, seperti di FL Studio 2026.
- `Shift juga memilih dengan alat Gambar, dan hanya menambah (LYNX)` di menu View (mati secara bawaan) membuat `Shift`+seret dengan Pensil menggambar kotak seleksi dan `Shift`+klik memilih sebuah not.
- Tahan `Alt` saat menyeret untuk mengabaikan snap. `Backspace` mematikan dan menyalakan snap.
- Dengan beberapa not terpilih, handle stretch meregangkan atau memampatkannya dalam waktu.

## Keyboard dan penggaris

Klik sebuah tuts di keyboard untuk mendengarnya. Makin ke kanan pada tuts, makin keras. `Ctrl`+klik sebuah tuts memilih not-nya. Seret dengan tombol tengah pada keyboard untuk membuat tuts lebih tinggi atau lebih pendek. Roda zoom vertikal juga bisa, yaitu kotak kecil di ujung bar gulir waktu: seret ke atas atau bawah, atau pakai roda mouse di atasnya.

`Tampilan › Gaya keyboard` di menu Piano roll memilih antara `Tuts datar` dan `Tuts piano (garis di antara tuts putih)`, yang menggambar keyboard tradisional.

Klik penggaris untuk mengatur posisi. `Ctrl`+seret, seret dengan klik kanan, atau klik dua kali lalu seret pada penggaris memilih not dalam rentang waktu. `Shift`+seret memindahkan rentangnya, dan seret dengan klik kanan saat sudah ada rentang di sana memindahkan tepinya yang lebih dekat. `Ctrl`+roda untuk zoom dan `Shift`+roda untuk menggulir.

## Toolbar

| Pengaturan | Fungsinya |
|---|---|
| Snap | "Main" mengikuti snap di toolbar utama, atau pilih satu untuk jendela ini. |
| Chord | Mengklik membuat chord yang dipilih, dengan not yang diklik sebagai root. `Shift+N` kembali ke not tunggal. Daftar yang sama adalah `Stempel akor` di menu Piano roll. |
| Tangga nada | Menyorot not dari sebuah tangga nada. Tombol terpisah men-snap not baru dan not yang dipindahkan, serta MIDI masuk, ke tangga nada yang dipilih. Not yang dipindahkan lalu bergerak per langkah tangga nada, sehingga chord tetap berada di tangga nada, dan `Shift+Up` serta `Shift+Down` memindahkan satu langkah tangga nada. |
| Slide (`S`) | Not baru menjadi not slide. Not berwarna sama yang sedang berbunyi meluncur ke sana (glide 808). Plugin yang di-host hanya punya satu pitch wheel, jadi di sana semua not yang berbunyi ikut membengkok. |
| Ghost note (`Alt+V`) | Menampilkan not channel lain di belakang notemu. |
| Warna not | Not baru mendapat warna ini. Ada 16. |
| Follow | Tampilan menggulir mengikuti playhead selama pattern diputar. |
| Kotak jalur | Memilih apa yang diedit jalur di bawah: Velocity, Pan, Fine pitch, Release, Mod X, Mod Y, Chance, atau Velocity range. |

## Step edit: memasukkan not satu per satu

Step edit memungkinkan kamu menulis satu baris not demi not dari keyboard MIDI, tanpa tekanan soal timing. Cocok untuk baris bass dan chord.

1. Pilih sebuah channel dan pattern tempat kamu ingin menulis.
2. Nyalakan `Input per langkah`, dengan `Ctrl+E`, tombol di toolbar, atau menu klik kanan tombol rekam. Transport harus berhenti.
3. Mainkan sebuah tuts. Not ditulis pada posisi itu, sepanjang satu step.
4. Lepaskan tuts. Posisi maju satu step, dan playhead di Piano roll menunjukkan di mana not berikutnya akan ditaruh.

Untuk menulis chord, tahan tuts-tutsnya bersamaan. Semuanya mendarat di step yang sama, dan posisi maju setelah semua tuts dilepas.

Memainkan tuts yang sama lagi pada step yang sama menggantikan not itu, jadi not yang salah mudah diperbaiki. Saat lagu diputar, step edit menyingkir dan perekaman biasa mengambil alih.

### Berapa panjang satu step?

Satu step adalah snap utama di toolbar, seperti di FL Studio. Pilih `1/16` dan setiap not sepanjang seperenam belas, dan posisi maju seperenam belas setiap kali. Jika snap utama tidak punya ukuran sendiri (misalnya none), grid Piano roll dipakai sebagai gantinya.

### Yang belum ada

- Kamu belum bisa memasukkan jeda (rest). Tombol numpad FL Studio untuk melewati satu step atau mundur satu step belum ada di LYNX SHARE. Untuk menyisakan celah, matikan step edit, klik penggaris untuk memindahkan posisi, lalu nyalakan lagi.
- Belum ada tombol untuk panjang not atau tie. Ubah panjang not sesudahnya di Piano roll.

Lihat juga [Merekam not](/wiki/recording/#recording-notes).

## Chance dan velocity range

Setiap not punya Chance dan Velocity range. Chance adalah seberapa besar kemungkinan not itu diputar setiap kali gilirannya tiba. Velocity range membuat velocity-nya bervariasi antara velocity not dan velocity itu ditambah range-nya. Pilih `Peluang` atau `Rentang velocity (LYNX)` di kotak jalur untuk mengeditnya. `Alat › Peluang (LYNX)` di menu Piano roll mengelompokkan not terpilih agar semuanya atau hanya satu di antaranya yang diputar, dan punya `Atur ulang peluang dan rentang velocity`.

## Alat not

Menu `Alat` di Piano roll membuka alat not FL Studio sebagai dialog. Alat-alat ini bekerja pada not terpilih, atau pada semua not bila tidak ada yang dipilih. Beberapa di antaranya:

| Alat | Tombol | Fungsinya |
|---|---|---|
| Limit | `Alt+K` | Menggeser not per oktaf ke dalam rentang tuts, lalu membatasinya. Di bawah `Pembatasan kunci / tangga nada` ia menjaga not tetap pada satu tuts dasar dan salah satu chord atau tangga nada FL Studio, dengan `Snap` diatur ke `Di atas`, `Di bawah`, atau `Bergantian`. `Lipat ke atas / bawah` dan `Transpose` menentukan ke mana not di luar rentang pergi |
| Flip | `Alt+Y` | `Balik horizontal` mencerminkan not dalam waktu. Dengan `Pertahankan waktu mulai`, yang pada awalnya menyala, waktu mulai dicerminkan dan panjang not tetap. `Balik vertikal` mencerminkan tuts di sekitar titik tengah rentangnya |
| Randomize | `Alt+R` | Perubahan acak pada velocity, pan, fine pitch, timing, dan panjang, serta pada Mod X, Mod Y, dan release |
| Scale levels | `Alt+X` | Menskalakan level not dari awal sampai akhir seleksi, dengan `Offset`, `Tengah` (nilai yang menjadi pusat skala), dan `Tegangan` |
| LFO | `Alt+O` | Menulis bentuk LFO ke level not. Klik kanan slider `Periode` untuk daftar dari 1 step sampai 512 step |

![Chopper di Piano roll: pola potongan, Time mul, dan level yang diberikannya pada not baru](/assets/img/wiki/chopper.webp)

## Akor

- **Stempel akor.** Kotak `Stempel akor` di toolbar memilih sebuah akor. Setiap klik Pensil lalu menulis seluruh akor pada tuts yang diklik. `Stempel chord: tuts yang diklik menjadi not teratas`, di menu Piano roll, menyusunnya ke bawah. `Shift+N` kembali ke not tunggal.
- **Pembantu akor (LYNX).** Pilih sebuah akor dan pilih `Alat › Pembantu chord...` di menu Piano roll. Jendelanya menunjukkan kunci yang disiratkan akor itu, kunci-kunci terkait dan akor yang mereka pinjamkan, dari yang umum ke yang jarang. Arahkan ke sebuah akor untuk mendengar perpindahannya, dan klik untuk menambahkannya setelah pilihan.
- **Lajur akor (LYNX).** `Chord lane (LYNX)` di menu `Tampilan` Playlist menampilkan akor lagu di atas track. Klik ganda lajur untuk menambah akor, atau klik kanan untuk `Deteksi akor dari not` dan `Deteksi akor dari clip audio yang dipilih`. Menu klip audio juga punya `Deteksi akor ke lajur akor`.

## Alat MIDI dan skrip

`Alat › Alat MIDI...` di menu Piano roll membuka panel dengan Arpeggiate, Chop, Connect, Ornament, Quantize, Recombine, Span, Strum, Time Warp, dan Velocity Shaper.

Kolom `Skrip` di menu `Alat` mencantumkan skrip piano roll: milik LYNX SHARE sendiri dan file `.pyscript`, termasuk yang ada di folder skrip FL Studio jika FL Studio terinstal. `Buka folder skrip...` membuka folder untuk skrip milikmu sendiri, dan `Jalankan lagi skrip terakhir` mengulang skrip terakhir.

## Tombol

| Perintah | Tombol | Fungsinya |
|---|---|---|
| Pilih semua | `Ctrl+A` | Memilih setiap not |
| Batalkan pilihan | `Ctrl+D` atau `Esc` | Mengosongkan seleksi |
| Salin, potong, tempel | `Ctrl+C` / `Ctrl+X` / `Ctrl+V` | Menyalin, memotong, atau menempel not |
| Duplikat | `Ctrl+B` | Menduplikasi seleksi |
| Hapus | `Del` | Menghapus seleksi |
| Transpose | `Shift+Up` / `Shift+Down` | Menggeser seleksi satu semiton |
| Transpose oktaf | `Ctrl+Up` / `Ctrl+Down` | Menggeser seleksi satu oktaf |
| Geser sedikit | `Shift+Left` / `Shift+Right` | Menggeser seleksi satu langkah grid |
| Gulir | `Up` / `Down` / `Left` / `Right` | Menggulir tampilan. Dengan ekstra LYNX `Tombol panah memindahkan pilihan tanpa Shift (LYNX)`, dan di layout Clip-launch dan Simple, tombol ini menggeser seleksi |
| Kuantisasi cepat | `Ctrl+Q` (`⌥⌘Q` di macOS) | Mengkuantisasi awal dan panjang |
| Kuantisasi awal | `Shift+Q` | Mengkuantisasi awalnya saja |
| Cacah | `Ctrl+U` | Mencacah not ke grid |
| Rekatkan | `Ctrl+G` | Menggabungkan not yang bersentuhan |
| Legato | `Ctrl+L` | Membuat setiap not bertahan sampai not berikutnya |
| Mute, unmute | `Alt+M` / `Shift+Alt+M` | Me-mute atau meng-unmute seleksi |
| Impor MIDI | `Ctrl+M` | Mengimpor file MIDI ke channel ini |
| Ekspor MIDI | `Ctrl+Shift+M` | Mengekspor pattern sebagai file MIDI |
| Zoom | `PageUp` / `PageDown` | Memperbesar atau memperkecil |

Alat not (Arpeggiate, Strum, Flip, Randomize, Quantize, Chop, dan lainnya) membuka dialog. Tombolnya ada di halaman [Pintasan](/wiki/shortcuts/).

## Baik diketahui

- Piano roll menampilkan satu channel dalam satu pattern. Ganti pattern saat ini dan ia menampilkan not pattern itu.
- Huruf alat tidak berfungsi saat piano keyboard ketik (`Ctrl+T`) menyala.
- Klik kanan menghapus dengan alat apa pun, jadi tidak perlu beralih ke Penghapus untuk satu not.
- `S` di sini adalah sakelar Slide. Di Playlist, huruf yang sama adalah alat Slip.
- Not yang bukan step biasa (tuts lain, not lebih panjang, slide) membuat baris channel di Channel rack menampilkan miniatur, bukan tombol step.

## Terkait

- [Channel rack](/wiki/channel-rack/)
- [Playlist](/wiki/playlist/)
- [Pintasan](/wiki/shortcuts/)
- [Format file](/wiki/file-formats/)
