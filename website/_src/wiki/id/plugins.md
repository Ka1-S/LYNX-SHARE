---
source: 5a97182144
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![Bagian bawah Plugin manager, dengan catatan bahwa setiap file plugin diperiksa di proses terpisah](/assets/img/wiki/plugin-manager-scan.webp)

LYNX SHARE menjalankan plugin instrumen dan efek dari pembuat lain. Ia menemukannya dengan memindai folder plugin, dan `Opsi › Pengelola plugin...` menampilkan apa yang ditemukan. Instrumen dan efek milik LYNX SHARE sendiri dijelaskan di [Instrumen dan efek bawaan](/wiki/built-in/).

## Memindai dan menambahkan plugin

1. Pilih `Opsi › Pindai plugin`. Progresnya tampil di bilah petunjuk dan kamu tetap bisa bekerja.
2. Jika plugin ada di folder tersendiri, buka `Opsi › Pengelola plugin...`, klik `Folder plugin...`, tambahkan folder itu, lalu klik `Cari plugin baru`.
3. Tekan `F8` untuk pemilih plugin dan ketik sebagian nama plugin.
4. Klik dua kali atau tekan `Enter`. Instrumen menjadi channel baru. Efek masuk ke insert Mixer yang dipilih.

Pada awal pertama, LYNX SHARE memindai folder plugin di latar belakang selagi kartu selamat datang terbuka. `Opsi › Wizard penyiapan (bahasa, audio, folder plugin)...` menampilkan folder-nya lagi. LYNX SHARE juga mencari plugin baru beberapa detik setelah setiap kali dijalankan.

## Format per sistem

| Sistem | Format yang dijalankan |
|---|---|
| Windows | VST3, CLAP, VST2, JSFX |
| macOS | VST3, CLAP, Audio Units, JSFX |
| Linux | VST3, CLAP, LV2, VST2, JSFX |

VST2 tidak dijalankan di macOS. Di Linux, plugin Windows bekerja lewat [yabridge](https://github.com/robbert-vdh/yabridge) dan Wine, yang kamu instal sendiri: tambahkan folder tujuan sinkronisasi yabridge sebagai folder plugin.

Skrip JSFX, format efek dan instrumen REAPER, berjalan di setiap sistem: 31 skrip gratis (dari chokehold, lisensi MIT) disertakan dengan LYNX SHARE, di Browser pada `Database plugin › Efek › JSFX` dan `Database plugin › Generator › JSFX` serta di pemilih plugin. Skrip di `Documents/LYNX/JSFX` dan di folder Effects REAPER juga ditemukan, dan `Pengaturan › File › Folder JSFX` menambahkan folder lain. LYNX SHARE menampilkan slider sebuah skrip di panelnya sendiri. Bagian `@gfx`, yaitu bagian skrip yang menggambar grafiknya sendiri (meter, kurva, keyboard), tidak digambar: skrip semacam itu tetap bunyi, tetapi kamu hanya mengaturnya lewat slider-nya.

## Plugin manager

| Kontrol | Fungsinya |
|---|---|
| Kotak pencarian | Menyaring berdasarkan nama, vendor, format, atau file |
| `Semua`, `Instrumen`, `Efek`, `Favorit`, `Gagal` | Memilih plugin mana yang dicantumkan |
| Kolom bintang | Menandai favorit |
| Kolom `Bit` | 32, 64, atau 32+64 (Windows) |
| Kolom `Status` | `OK`, `File tidak ditemukan`, atau `Gagal dimuat` |
| `Cari plugin baru` | Memindai file yang belum ada di daftar |
| `Pindai ulang semua...` | Melupakan file yang gagal dan memeriksa ulang setiap file |
| `Folder plugin...` | Mengedit folder yang dipindai |
| `Tambah file plugin...` | Menambahkan satu file plugin |

Setiap file plugin diperiksa di proses terpisah. File yang crash atau hang selama 30 detik ditandai gagal dan dilewati kemudian. Di Windows, file yang gagal dicantumkan beserta alasannya di `%APPDATA%\LYNX\scan-failures.log`.

Folder standar dipindai, ditambah yang kamu tambahkan:

- Windows: `Common Files\VST3`, `Common Files\CLAP`, `Common Files\VST2`, `VSTPlugins` dan `Steinberg\VSTPlugins` di bawah Program Files, serta folder yang dipakai FL Studio jika terinstal.
- macOS: `VST3`, `Components`, dan `CLAP` di `~/Library/Audio/Plug-Ins` dan `/Library/Audio/Plug-Ins`.
- Linux: `~/.vst3`, `~/.clap`, `~/.lv2`, `~/.vst`, dan folder yang sama di bawah `/usr/lib` dan `/usr/local/lib`.

## Jendela plugin yang menempel dan yang terpisah

Editor plugin terbuka di dalam jendela utama, seperti panel lainnya. `Terlepas` di menu jendela plugin memberi plugin itu jendelanya sendiri, dan `Selalu di atas` di menu yang sama menjaga jendela yang terpisah tetap di atas jendela LYNX SHARE yang lain.

`Lepaskan semua plugin baru` di `Opsi › Pengaturan umum...` membuka setiap plugin yang kamu tambahkan dalam keadaan terpisah. `Alat › Alihkan semua editor plugin ke` mengatur `Terpasang` atau `Terlepas` untuk semua plugin di proyek.

## Menjalankan plugin di proses terpisah

Secara bawaan plugin berjalan di dalam LYNX SHARE, sehingga plugin yang crash bisa menjatuhkan programnya. Sebagai opsi, setiap plugin berjalan di prosesnya sendiri.

1. Buka `Opsi › Pengaturan umum...`.
2. Nyalakan `Jalankan plugin di proses terpisah (melindungi LYNX SHARE dari crash)`.
3. Buka ulang proyek agar berlaku pada plugin yang sudah terbuka.

Jika plugin semacam itu crash atau berhenti merespons, ia dibisukan, pesan muncul, dan LYNX SHARE tetap berjalan. `Muat ulang` di pesan itu menjalankan plugin lagi dengan pengaturan dari penyimpanan atau backup terakhir, tanpa membuka ulang proyek. Editor plugin terbuka di jendelanya sendiri dan tidak bisa ditempelkan atau dipin.

Untuk melakukannya pada satu plugin saja, pakai `Jalankan di proses terpisah` atau `Selalu jalankan <plugin> di proses terpisah` di menu wrapper jendela plugin. Saat editor plugin crash, pesan yang muncul juga menawarkan yang kedua.

Ini bekerja di Windows dan Linux, dan sejak 0.1.25 di macOS.

Plugin yang crash di dalam LYNX SHARE dimatikan, dan pesannya juga menawarkan `Muat ulang`. Setelahnya, pakai `Muat ulang plugin yang mogok` di menu channel atau menu slot efek.

## Plugin 32-bit (khusus Windows)

Di Windows, plugin VST2 dan VST3 32-bit berjalan lewat bridge (`LYNX-bridge32.exe`). Bridge tidak menambah latensi. Biaya per bloknya kecil: di PC uji, sekitar 0,02 sampai 0,03 ms lebih banyak per blok 256 sampel dibanding di proses LYNX SHARE sendiri, sama seperti plugin 64-bit di proses terpisah. Plugin yang crash di dalamnya berhenti sendiri sementara LYNX SHARE tetap memutar. Editor plugin yang dibridge terbuka di jendelanya sendiri dan tidak bisa ditempelkan atau dipin. Jika build 32-bit dan 64-bit dari sebuah plugin sama-sama terinstal, `Ukuran bit` di `Pengaturan wrapper` jendela plugin memilih mana yang dimuat.

## Plugin performance monitor

![Plugin performance monitor: satu baris per instrumen dan efek beserta porsi waktu pemrosesannya](/assets/img/wiki/plugin-monitor.webp)

`Alat › Monitor performa plugin...` mencantumkan setiap instrumen dan efek beserta waktu pemrosesan yang dipakainya: saat ini, rata-rata, dan puncaknya. 100% berarti satu inti prosesor sibuk selama audio berlangsung.

| Pengaturan | Fungsinya |
|---|---|
| `Cari` | Menyaring berdasarkan plugin, channel, atau insert |
| `Hanya plugin` | Menyembunyikan instrumen dan efek milik LYNX SHARE sendiri |
| `Bekukan` | Menghentikan pembaruan angka |
| `Reset saat diputar` | Memulai rata-rata dan puncak dari awal setiap kali pemutaran dimulai |
| `Reset` | Menghapus rata-rata dan puncak sekarang |

## Kirim output sebuah instrumen ke insert terpisah

Plugin instrumen dengan beberapa output bisa memutar tiap output di insert Mixer-nya sendiri. Di jendela plugin, klik `Pengaturan wrapper`, lalu tab `Pemrosesan`. Di bawah `Koneksi`, tiap output punya lampu yang menyalakan atau mematikannya dan sebuah angka: berapa insert setelah insert milik channel itu tempat output tersebut diputar. `Petakan output otomatis` memberi tiap output insert berikutnya, dan `Reset` kembali ke nilai bawaan.

## Plugin bawaan FL Studio

Plugin native FL Studio, seperti Sytrus, Harmor, dan Patcher, hanya berjalan di dalam FL Studio. Untuk memakainya di LYNX SHARE, gunakan versi plugin FL Studio yang disertakan bersamanya. Di Windows, plugin itu terpasang sebagai `FL Studio VSTi` dan `FL Studio VSTi (Multi)` di `C:\Program Files\Common Files\VST2`. Di macOS, plugin itu berupa Audio Unit.

1. Pindai plugin. Keduanya muncul sebagai instrumen dengan vendor Image-Line. Pemindaian pertama bisa memakan waktu, karena seluruh FL Studio dijalankan di dalam plugin.
2. Tambahkan `FL Studio VSTi` ke sebuah channel dan buka jendelanya. Klik logo FL Studio untuk membuka jendela FL Studio sendiri, dengan Channel rack, Mixer, dan browser-nya.
3. Di Channel rack FL Studio, tambahkan instrumen. Plugin FL Studio baru dimulai dengan satu Sampler kosong dan tidak mengeluarkan suara sampai kamu menambahkan satu instrumen. Not dari LYNX SHARE memainkan channel yang dipilih di Channel rack FL Studio.
4. Pattern FL Studio sendiri dimainkan saat LYNX SHARE memutar, pada tempo LYNX SHARE.

Apa yang kamu buat di dalam FL Studio disimpan bersama proyek LYNX SHARE. `FL Studio VSTi (Multi)` punya 16 output stereo, yang bisa dimainkan di insert terpisah (lihat bagian di atas). Lisensi FL Studio-mu menentukan plugin FL mana yang berfungsi di dalamnya. LYNX SHARE tidak memuat file plugin FL Studio dengan sendirinya.

Jika plugin FL Studio tercantum sebagai `Gagal dimuat`, klik kanan di `Opsi › Pengelola plugin...` dan pilih `Coba lagi (pindai file ini sekarang)`.

## Plugin LYNX sendiri di DAW lain

Efek dan instrumen milik LYNX SHARE sendiri, seperti Facet EQ, Apex Limiter, LYNX Tune, dan LYNX Model, juga tersedia sebagai plugin untuk DAW lain. Semuanya unduhan terpisah dan opsional di [halaman rilis](https://github.com/Ka1-S/LYNX-SHARE/releases): `LYNX-Plugins-<version>` untuk Windows, macOS, dan Linux.

- Semua plugin ada dalam satu file CLAP, `LYNX Plugins.clap`. Daftar pendek juga tersedia sebagai VST3 dan, di Linux, sebagai LV2.
- Instrumen dalam paket: LYNX FM10, LYNX Model, LYNX Fourfold, LYNX Wavecoil, dan LYNX Duoloom.
- Di Windows, pilih `LYNX-Plugins-<version>-win-x64.7z` (sekitar 20 MB). `.zip` (sekitar 190 MB) berisi file yang sama.
- Jalankan skrip instalasi di dalam arsip (`install.cmd` di Windows, `install.sh` di macOS dan Linux), lalu pindai ulang plugin di DAW-mu.
- Plugin membuka editor yang sama seperti di dalam LYNX SHARE, dan state-nya bisa dibuka di LYNX SHARE sebagai proyek.

Daftar lengkapnya ada di [PLUGINS-PACK.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/docs/PLUGINS-PACK.md).

## Folder Plugin database

Folder-folder di Plugin database milik [Browser](/wiki/browser/), pemilih plugin, dan menu plugin adalah sebuah folder di disk: `LYNX/Plugin database` di folder Documents kamu. Untuk membukanya, klik kanan `Database plugin` di Browser dan pilih `Buka`.

- `Efek` dan `Generator` berisi satu file `.lynxplugin` untuk tiap plugin. Buat folder dan subfolder (hingga 4 tingkat) lalu pindahkan file ke dalamnya.
- Ganti nama file untuk mengganti nama plugin di menu. Hapus file untuk mengeluarkan plugin dari menu. Plugin tidak dihapus dari sistem.
- `Terinstal` punya satu entri untuk setiap plugin. Salin satu ke `Efek` atau `Generator` untuk memunculkan kembali sebuah plugin.

## Buka proyek tanpa pluginnya

`File › Buka tanpa plugin pihak ketiga...` membuka proyek LYNX SHARE dengan semua plugin pihak ketiga dimatikan, untuk proyek yang tidak mau terbuka atau crash saat dimuat. Pengaturan tersimpan plugin tetap dipertahankan. `File › Nyalakan kembali plugin...` menyalakannya lagi.

## Saat plugin tidak terinstal

LYNX SHARE lebih dulu mencari plugin yang sama lewat pengenalnya, lalu lewat file, lalu lewat nama. Proyek yang disimpan dengan VST2 terbuka dengan VST3 dari produk yang sama, dan sebaliknya, tetapi plugin dimainkan dengan pengaturan bawaannya.

Jika sebuah efek sama sekali tidak terinstal, efek LYNX SHARE dengan peran yang sama mengambil alih slotnya dan aslinya tetap ada di proyek. Jika pengaturan tersimpan plugin bisa dibaca, penggantinya dimulai dengan pengaturan yang sesuai. Sakelarnya adalah `Ganti plugin yang hilang dengan padanan LYNX SHARE` di `Opsi › Pengaturan umum...`. Lihat [Instrumen dan efek bawaan](/wiki/built-in/). `Bantuan › File hilang...` mencantumkan plugin yang diganti.

## Perlu diketahui

- Jendela plugin yang dijalankan punya bilah preset: program milik plugin itu sendiri, presetmu, `Simpan preset...`, `Muat file preset...`, dan `Ekspor file preset...`. File `.fxp`, `.fxb`, dan `.vstpreset` hanya bisa dimuat ke plugin yang berjalan di dalam LYNX SHARE, bukan di proses terpisah.
- Monitor hanya mengukur selama jendelanya terbuka.
- Selama jendela sebuah plugin sedang fokus, tombol yang tidak dipakai plugin memainkan keyboard piano ketik. Di Windows, dengan tombol keyboard di header jendela dimatikan, LYNX SHARE menangani tombol sebelum plugin, termasuk pintasan.
- Menu parameter milik plugin VST3 sendiri dimulai dengan item-item LYNX SHARE, seperti `Buat clip otomasi`. Lihat [Otomasi](/wiki/automation/).
- `MPE` di bawah `MIDI` pada `Pengaturan wrapper` sebuah plugin mengirim tiap not di channel MIDI-nya sendiri. Lihat [Kontroler MIDI](/wiki/midi-controllers/).
- Instrumen yang hilang belum diganti. Plugin instrumen yang hilang menjadi synth bawaan yang dipilih berdasarkan nama channel.

## Terkait

- [Instrumen dan efek bawaan](/wiki/built-in/)
- [Browser](/wiki/browser/)
- [Mixer](/wiki/mixer/)
- [Pemecahan masalah](/wiki/troubleshooting/)
