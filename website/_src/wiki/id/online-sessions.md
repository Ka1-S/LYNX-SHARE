---
source: 7a067620a3
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Ada dua cara mengerjakan proyek bersama orang lain, dan keduanya ada di `File › Sesi online`. Paket adalah file yang Anda kirim ke teman, yang lalu mengirim sebuah bagian kembali. Tidak butuh jaringan, akun, atau server. Sesi live menghubungkan semua orang lewat internet melalui relay LYNX SHARE, dan setiap perubahan sampai ke semua orang. Hingga 4 orang ikut dalam satu proyek, termasuk Anda.

## Mengirim proyek ke teman

![Kirim proyek](/assets/img/wiki/session-send.webp)

1. Buka proyek dan pilih `File › Sesi online › Kirim proyek...`.
2. Ketik nama Anda dan nama teman Anda.
3. Pilih apa yang disimpan teman Anda saat sesi berakhir: `Hanya bagiannya sendiri (disarankan)` atau `Salinan lengkap proyek`.
4. Simpan file `.lynxpack`.
5. Kirim file itu dengan cara apa pun: e-mail, folder bersama, flash disk.

Paket berisi proyek, semua sample dan rekaman yang dipakainya, serta render audio ("stand-in") dari bagian yang memakai plugin pihak ketiga. Teman Anda mendengar bagian-bagian itu tanpa memiliki plugin-mu.

## Merekam sebuah bagian dan mengirimnya kembali

Teman Anda melakukan ini:

1. Buka `.lynxpack` dengan `File › Buka...`. Sebuah ringkasan menunjukkan siapa yang mengirim dan insert mixer serta track Playlist mana yang menjadi milik Anda. Klik `Buka`.
2. Tambahkan channel, pattern, dan audio Anda sendiri pada insert dan track Playlist milik Anda. Materi host dibiarkan apa adanya.
3. Pilih `File › Sesi online › Kirim balik bagianku...` lalu kirim paket baru itu ke host.

Setiap tamu mendapat sebuah warna, 20 insert mixer, dan 16 track Playlist.

## Menggabungkan sebuah bagian

Host melakukan ini:

1. Buka proyek yang tadi dikirim.
2. Pilih `File › Sesi online › Gabungkan bagian...` lalu pilih paket yang dikirim kembali teman Anda.
3. Channel, pattern, not, clip, dan insert teman Anda ditambahkan dengan warnanya. Tidak ada milik Anda yang diubah.

Penggabungan adalah satu langkah undo. Bagian yang lebih baru dari teman yang sama menggantikan yang sebelumnya.

## Memulai atau bergabung ke sesi live

![Mulai sesi live](/assets/img/wiki/session-start.webp)

Host memulai sesi:

1. Buka proyek dan pilih `File › Sesi online › Mulai sesi live...`.
2. Ketik nama Anda.
3. Di bawah `Tamu boleh menyunting`, pilih `Hanya channel, pattern, insert, dan barisnya sendiri (disarankan)` atau `Semuanya`. Di bawah `Saat sesi berakhir, tamu menyimpan`, pilih bagian mereka sendiri atau salinan lengkap.
4. Klik `Awal`, lalu salin kode undangan dan kirim ke hingga 3 orang.
5. Saat seseorang meminta bergabung, klik `Izinkan masuk`.

Tamu bergabung:

1. Pilih `File › Sesi online › Gabung ke sesi live...`.
2. Ketik nama Anda, tempel kode undangan, lalu klik `Gabung`.
3. Tunggu sampai host mengizinkan Anda masuk. Proyek host terbuka.

## Selama sesi live

![Obrolan sesi](/assets/img/wiki/session-chat.webp)

Menu `File › Sesi online` memiliki perintah berikut selama sesi berjalan:

| Perintah | Fungsinya |
|---|---|
| `Obrolan sesi...` | Membuka obrolan. Item menu menampilkan jumlah pesan yang belum dibaca |
| `Ikuti transport host` | Untuk tamu: play, stop, dan posisi mengikuti host |
| `Orang dan izin...` | Untuk host: apa yang boleh diubah tiap orang, dan apa yang disimpan masing-masing di akhir |
| `Bagikan plugin ke para tamu...` | Untuk host: plugin milik Anda yang boleh dipakai tamu. Item menu menunjukkan berapa banyak yang dibagikan |
| `Tampilkan kode undangan...` | Untuk host: menampilkan kode lagi, dengan tombol `Salin` |
| `Akhiri sesi live` | Untuk host. Semua orang keluar, dan kodenya berhenti berlaku |
| `Keluar dari sesi live` | Untuk tamu. Bagian Anda dari proyek tetap bersama Anda |

Chat menyimpan 300 pesan terakhir. Orang yang bergabung terlambat, atau kembali setelah koneksi terputus, mendapatkannya dari host. Chat tidak disimpan bersama proyek: saat sesi berakhir chat hilang, jadi salin yang ingin Anda simpan sebelum itu.

Di `Orang dan izin...`, setiap orang mendapat salah satu dari empat peran: `Channel, pattern, insert, dan barisnya sendiri`, `Bagiannya sendiri + tempo dan pengaturan proyek`, `Semuanya`, atau `Hanya mendengarkan (tanpa suntingan)`. Mematikan sebuah izin tidak pernah menghapus apa pun. Pilihan kelima, `Keluarkan dari sesi`, mengeluarkan orang itu dari sesi. Secara bawaan sesi lalu mendapat kode undangan baru untuk yang bergabung berikutnya, dan orang yang masih di dalamnya terus berjalan; `Pertahankan kode yang sama` mempertahankan kode lama.

### Batas obrolan

`Obrolan sesi...` adalah obrolan teks biasa untuk orang-orang di dalam sesi. Batasnya:

- Satu pesan paling banyak 600 byte. Teks yang lebih panjang dipotong, tidak pernah di tengah sebuah karakter. Huruf seperti ä atau 例 memakai lebih dari satu byte, jadi pesan dalam aksara itu memuat lebih sedikit karakter.
- Karakter kontrol dihapus, dan spasi serta baris kosong di awal dan akhir dibuang.
- Setiap komputer menyimpan 300 baris terakhir. Tamu yang bergabung terlambat diberi 60 baris terbaru.
- Tidak ada yang disimpan. Obrolan bukan bagian dari proyek, dan hilang saat sesi berakhir atau Anda keluar. Salin apa pun yang ingin Anda simpan.
- Pesan tamu masuk ke host lebih dulu dan kembali ke semua orang menurut urutan host. Jika Anda tidak terhubung, obrolan memberi tahu bahwa pesan tidak terkirim.

## Plugin yang tidak dimiliki orang lain

Channel atau insert yang pluginnya tidak terpasang di komputer Anda memainkan stand-in, dan menampilkan lencana `R` kuning di Channel rack dan Mixer.

- Dalam paket, stand-in adalah render audio yang dibuat saat paket disimpan. Stand-in mengikuti clip yang Anda pindahkan, tetapi tidak mengikuti perubahan not dari plugin yang tidak Anda memiliki. Minta pemiliknya mengirim paket baru.
- Dalam sesi live, bagian yang memakai plugin yang tidak dimiliki seseorang di-render oleh orang yang memilikinya dan di-stream ke yang lain sebagai audio.

## Bagikan plugin Anda ke para tamu

Di sesi live, host bisa membiarkan tamu memakai plugin yang hanya dimiliki host.

Host melakukan ini:

1. Pilih `File › Sesi online › Bagikan plugin ke para tamu...`.
2. Centang plugin yang akan dibagikan. `Cari di plugin Anda` mempersempit daftar. Tidak ada yang dibagikan sampai Anda mencentangnya.

Tamu melakukan ini:

1. Buka menu plugin salah satu channel atau slot efek Anda. Plugin yang dibagikan muncul lebih dulu, di bawah `Di komputer <host>`.
2. Pilih salah satunya. Jendelanya mencantumkan parameter plugin sebagai slider, dengan `Cari parameter`.
3. Tambahkan not dan gerakkan slider. Jendela menampilkan `Memperbarui...` saat komputer host sedang me-render, lalu `Terbaru`.

- Plugin tetap berada di komputer host dan berjalan dengan lisensi host. LYNX SHARE tidak pernah mengirim plugin, file, preset, atau lisensinya.
- Tamu mendengar hasil render yang mengikuti not dan nilai setelah beberapa saat. Ia tidak diputar secara langsung, dan tamu tidak mendapat jendela milik plugin itu sendiri.
- Selama host tidak ada, render terakhir yang diputar. Pembagian berhenti saat sesi berakhir, dan render terakhir tetap ada.
- Tamu dengan peran `Hanya mendengarkan (tanpa suntingan)` tidak bisa memakai plugin yang dibagikan.
- Sebagian lisensi plugin tidak mengizinkan orang lain mengoperasikan plugin, bahkan dari jarak jauh. Periksa tiap lisensi sebelum Anda membagikan.

Biaya dan batas:

- Komputer host mengerjakan semuanya. Ia memainkan not tiap tamu melalui plugin yang dibagikan dan me-render suaranya, lalu mengirim audio ke tamu. Host yang lambat atau plugin yang berat memperlambat render bagi semua orang yang memakainya, dan itu memakai CPU di host selama tamu mengedit.
- Gerakan slider tamu dikumpulkan dan ditulis beberapa kali per detik, bukan pada setiap gerakan mouse. Host menerima paling banyak 40 perubahan parameter per detik dari tiap tamu, dengan lonjakan singkat hingga 120. Selebihnya, perubahan ditolak sampai jatahnya terisi lagi, jadi sapuan yang sangat cepat bisa tiba bertahap.
- Host bisa membagikan paling banyak 32 plugin sekaligus. Sebuah plugin mencantumkan paling banyak 1024 parameter.
- Hanya not, otomasi, dan nilai parameter dari 0 sampai 1 yang dikirim ke host. State tersimpan, preset, dan file milik plugin tidak ikut.
- Tamu mendengar hasil render, jadi perubahan terdengar setelah beberapa saat. Editor menampilkan `Dimainkan oleh <host>`, dan baris statusnya menampilkan `Memperbarui...` saat host me-render.

## Apa yang lewat jaringan

Paket adalah file. Tidak ada yang diunggah ke mana pun.

Sesi live hanya terhubung selama Anda berada di dalamnya. Semuanya lewat relay `relay.lynx-share.com`, dienkripsi end-to-end dengan kunci yang berasal dari kode undangan. Relay meneruskan data tanpa bisa membacanya. Relay melihat alamat IP-mu, kapan Anda terhubung, dan berapa byte yang lewat. Orang lain di sesi melihat nama Anda, suntingan Anda, sample yang dipakai bagian Anda, dan apakah Anda sedang memutar atau merekam. Mereka tidak melihat alamat IP-mu. Rinciannya ada di [kebijakan privasi](https://github.com/Ka1-S/LYNX-SHARE/blob/main/PRIVACY.md).

## Perlu diketahui

- `Hanya bagiannya sendiri` adalah kesopanan antar musisi, bukan perlindungan salin. Paketnya zip biasa.
- Semua orang dalam sesi sebaiknya memakai LYNX SHARE 0.1.33. Tamu dengan 0.1.32 bisa bergabung dan mengedit, tetapi memutar insert yang efeknya dimatikan dengan efek menyala, dan tidak menampilkan track yang disematkan maupun catatan track dan insert; sisi 0.1.33 menampilkan pemberitahuan untuk memperbarui. Dalam sesi yang host-nya memakai 0.1.32, sakelar efek, track yang disematkan, dan catatan dari tamu 0.1.33 tidak bertahan. Tamu dengan 0.1.31.x juga tetap memakai tempo dan pengaturan proyeknya sendiri, dan host diberi tahu. Ringkasan paket memberi peringatan jika versinya berbeda.
- Belum dibagikan dalam sesi live: VCA, volume utama, modulator, grid clip, groove, snapshot mix, dan tampilan Master. Perubahan pada salah satunya tetap di komputer Anda, dan sebuah petunjuk menyebutkannya saat pertama kali.
- Tamu yang koneksinya putus tersambung kembali sendiri dan suntingannya tetap ada.
- Jika LYNX SHARE milik host tertutup selama sesi, saat dijalankan berikutnya program menawarkan untuk melanjutkannya, dan para tamu tersambung kembali sendiri.
- Jika LYNX SHARE milik tamu tertutup selama sesi, saat dijalankan berikutnya akan ditanya apakah mau masuk kembali. `Masuk lagi` mengembalikan Anda sebagai orang yang sama, dengan bagian Anda dan semua yang sudah Anda ubah. Ini berlaku selama 12 jam.
- Versi Linux bisa menjadi host sesi live sejak 0.1.26.
- Dalam sesi live, undo dan redo hanya mengembalikan suntingan Anda sendiri.
- Siapa pun yang memiliki kode undangan bisa meminta bergabung, tetapi hanya setelah host mengizinkan mereka masuk.
- Dalam mode offline (`Opsi › Pengaturan umum...`, `Mode offline`) LYNX SHARE tidak terhubung, jadi Anda tidak bisa memulai atau bergabung ke sesi live. Mengirim proyek sebagai paket tetap bisa.

## Terkait

- [Yang hanya dilakukan LYNX SHARE: sesi online](/why/#online)
- [Format file](/wiki/file-formats/)
- [Plugin](/wiki/plugins/)
- [Undo dan riwayat](/wiki/undo-history/)
- [Pemecahan masalah](/wiki/troubleshooting/)
- [Beberapa proyek sekaligus](/wiki/multi-window/)
