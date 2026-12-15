---
source: 98b33eb98a
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![Mixer](/assets/img/mixer.webp)

Setiap channel diputar lewat sebuah insert Mixer (track Mixer, juga disebut insert). Track Playlist bukan track Mixer: track Playlist hanya berisi klip, dan sebuah klip diputar lewat insert channel-nya di mana pun letaknya, jadi track Playlist 1 bukan insert 1. Setiap insert memiliki fader, pan, mute dan solo, meter puncak, hingga 25 slot efek dengan jumlah dry/wet masing-masing, dan EQ bawaan. Semua insert berakhir di Master kecuali Anda mengarahkannya ke tempat lain. Tekan `F9` untuk menampilkan atau menyembunyikan Mixer.

Satu proyek bisa memiliki hingga 500 insert. Mixer memiliki strip tambah untuk insert baru. Kotak di bilah judul Mixer memilih satu dari delapan tata letak strip, dari `Ringkas` sampai `Ekstra besar`.

## Memasang efek pada channel

1. Di [Channel rack](/wiki/channel-rack/), pilih channel lalu tekan `Ctrl+L`. Channel masuk ke insert kosong, yang mengambil nama dan warnanya.
2. Tekan `F9` untuk menampilkan Mixer lalu klik strip insert itu.
3. Di panel efek, klik slot kosong dan pilih sebuah efek.
4. Klik nama slot untuk menampilkan atau menyembunyikan jendela efeknya.
5. Klik lampu slot untuk mem-bypass efek dan membandingkan.

## Mengirim channel ke insert

Di Channel rack, seret kotak rute channel (atau pakai roda di atasnya) untuk memilih nomor insert. Klik dua kali kotak itu menampilkan insert tersebut di Mixer.

`Ctrl+L` di Channel rack bekerja pada beberapa channel terpilih sekaligus. Masing-masing masuk ke insert kosongnya sendiri.

Saat Mixer sedang fokus, `Ctrl+L` (`Rutekan channel terpilih ke track ini`) mengirim channel terpilih ke insert terpilih, dan `Ctrl+Shift+L` (`Rutekan channel terpilih mulai dari track ini`) mengirimnya ke insert berurutan mulai dari situ.

Untuk memasangkan track Playlist dengan insert, `Tautkan track Playlist ke track mixer` di menu Playlist menautkan track 1 ke insert 1, track 2 ke insert 2, dan seterusnya, untuk proyek ini. Menunjuk header track Playlist memberi tahu di mana klipnya terdengar (`Petunjuk routing (LYNX)` di Settings › LYNX extras).

## Memilih dan memindahkan insert

- Klik sebuah strip untuk memilihnya.
- `Ctrl`+klik, atau seret melintasi strip, memilih sebuah rentang. `Ctrl+Shift`+klik menambah atau menghapus satu.
- Seret strip ke samping, atau tekan `Alt+Left` dan `Alt+Right`, untuk memindahkan insert terpilih.
- Klik kanan strip untuk menu insert. `F2` mengganti nama dan warna insert terpilih.
- `Del`, atau `Delete` di menu insert, menghapus insert terpilih. LYNX SHARE bertanya dulu. Centang `Ingat pilihan saya` untuk melewati pertanyaan itu lain kali.

Memindahkan, menyisipkan, atau menghapus insert membuat send, sidechain, dan otomasi tetap menempel pada insert-nya.

Bagian `Mixer` di menu insert dan `Opsi › Mixer` memiliki dua perintah lagi. `Atur insert seperti Playlist` memindahkan insert yang tertaut ke track Playlist ke depan, sesuai urutan Playlist. Dengan `Simpan tautan ke insert yang dihapus, berwarna abu-abu (LYNX)` menyala, send yang masuk ke insert yang dihapus tetap ada, berwarna abu-abu, jadi Anda bisa menyambungkannya lagi.

## Hukum pan

Knob pan sebuah insert mengikuti hukum panning milik FL Studio. Proyek menyimpan pilihannya di `Opsi › Pengaturan proyek (tempo, birama)...`, di bawah `Hukum panning`. Proyek baru mulai dengan `Sirkular`. Proyek yang diimpor dari FL Studio mempertahankan hukum saat disimpan.

| Hukum | Tengah | Di-pan ke satu sisi |
|---|---|---|
| `Sirkular` | Kedua sisi 0 dB | Sisi yang Anda tuju naik, sampai +3 dB di tepi. Sisi lainnya turun dan senyap di tepi |
| `Segitiga` | Kedua sisi 0 dB | Sisi yang lebih keras tetap 0 dB, sisi lainnya turun secara garis lurus sampai senyap |

Beberapa nilai, untuk suara mono yang di-pan ke kanan:

| Knob | `Sirkular` kiri / kanan | `Segitiga` kiri / kanan |
|---|---|---|
| Tengah | 0 dB / 0 dB | 0 dB / 0 dB |
| 50 % kanan | -5.3 dB / +2.3 dB | -6.0 dB / 0 dB |
| 100 % kanan | senyap / +3.0 dB | senyap / 0 dB |

Hukum ini dipakai oleh insert Mixer dan oleh channel Sampler. Ia juga mengatur pan channel yang menjadi host plugin dalam proyek dengan level FL. Untuk channel itu, pan bergerak dalam langkah 1/64, seperti di FL Studio.

LYNX SHARE hanya memiliki dua hukum milik FL Studio. Belum ada daftar hukum lain (-2.5 dB, -4.5 dB, -6 dB) dan belum ada mode pan per track. Jika sebuah mix terdengar lebih keras di sisi-sisinya daripada yang Anda duga, coba `Segitiga`.

Lihat [Dasar-dasar mixing](/learn/mixing-basics/) untuk gambaran pan bagi pemula.

## Mute dan solo

Klik lampu mute untuk me-mute insert. Klik kanan atau `Ctrl`+klik untuk solo. `S` men-solo insert terpilih, dan `Alt+S` men-solo-nya bersama insert yang mengumpannya.

Insert yang dibisukan tetap menggerakkan meternya. Di proyek baru dan di proyek FL Studio yang diimpor, ia juga tetap menjalankan efeknya, dan hanya outputnya ke Master serta send-nya yang diputus. Supaya insert yang dibisukan berhenti memproses, nyalakan `Insert yang dibisukan tidak memproses (LYNX, hemat CPU; proyek ini)` di bagian `Mixer` pada menu insert atau di `Opsi › Mixer`. Meternya lalu berhenti dan efeknya mulai dari awal saat Anda membatalkan bisunya.

## Efek

Panel efek menampilkan slot dari insert terpilih, sepuluh baris sekaligus; daftarnya bisa digulir saat insert memiliki lebih banyak. Tab `+` di bawah daftar menambah satu slot, satu per klik, hingga 25.

- Seret sebuah slot, atau pakai roda di atasnya, untuk memindahkannya ke atas atau ke bawah.
- Klik kanan sebuah slot untuk opsinya (ganti, pindah, hapus).
- `Hapus...` di menu sebuah slot, atau `Del` selama menu terbuka, bertanya dulu sebelum menghapus plugin, seperti di FL Studio. Dengan `Ingat pilihan saya` dicentang, ia tidak bertanya lagi, dan `Kelola pesan` di pengaturan General memunculkan lagi pertanyaannya.
- `Kelompokkan ke rak efek audio` di menu slot memasukkan efek ke rack baru, dan `Kelompokkan semua ke rak efek audio` melakukannya untuk seluruh chain. `Pisahkan grup` mengembalikan efek rack satu-chain ke slot-slot.
- Sakelar di header panel menyalakan atau mematikan semua efek insert itu. Begitu pula colokan di baris ikon di bawah setiap strip, seperti di FL Studio; klik kanan colokan itu untuk membuka editor efek insert.
- Anda bisa menyeret efek dari database Plugin di [Browser](/wiki/browser/) ke sebuah insert atau slot efek.
- Untuk menyalin efek ke insert lain, seret `Simpan preset sebagai...` dari menu slot ke strip insert itu (salinannya masuk ke slot kosong pertamanya) atau ke sebuah slot di panel efek (menggantikan isinya). Salinan mempertahankan pengaturan plugin saat ini. Dengan `Seret slot efek ke insert lain untuk menyalinnya (LYNX)` menyala, seperti bawaannya, Anda juga bisa menyeret nama slot keluar dari panel ke sebuah strip.
- Untuk menyalin seluruh insert, seret `Simpan state track mixer sebagai...` dari submenu `File` di menu insert ke strip lain. Insert itu mendapat efek, level, pan, EQ, nama, dan warna yang sama, dan tetap memakai routing-nya sendiri.
- `Suara bersih` di menu insert menaruh rantai pembersih vokal siap pakai pada insert.

## Edison di sebuah slot

Edison, editor dan perekam audio, bisa berada di slot efek mana pun, beberapa per insert. Jendelanya adalah editor audio dengan satu baris kontrol rekaman.

- `Buka editor audio` (`Ctrl+E`) di menu insert memuat Edison ke slot kosong pertama insert dan membukanya. `Buka editor audio dan rekam` (`Shift+E`) memuatnya siap merekam saat lagu diputar.
- Mode rekam adalah `Sekarang`, `Saat input` (bawaan: ia menunggu input melewati threshold), `Input`, dan `Saat putar`. `Tambahkan` menaruh rekaman baru setelah audio yang sudah ada. Waktu rekam maksimum adalah `Selamanya` atau 1, 3, 5, 10, 30, atau 60 menit: slot baru dimulai pada 30, `Buka editor audio dan rekam` mengaturnya ke 5.
- `Sync` memutar audio Edison pada waktu lagu selama lagu diputar.
- Edison terus merekam setelah Anda menutup jendelanya.
- `Alat › Makro › Hapus semua instance Edison` mengosongkan setiap slot Edison di proyek, setelah ada pertanyaan.
- Slot Edison di proyek FL Studio (.flp) terbuka bersama audionya.

## EQ insert

Setiap insert memiliki EQ sendiri. Seret sebuah band untuk mengatur frekuensi dan levelnya, pakai roda untuk lebarnya, dan klik dua kali sebuah band untuk mengembalikannya ke 0 dB. Klik kanan judul EQ untuk mem-bypass-nya. Kalau Anda ingin Mixer tanpa EQ bawaan, proyek baru bisa diatur untuk dimulai dengan mixer bersih.

## Routing, send, dan sidechain

![Mixer dengan insert Kick terpilih, send-nya digambar sebagai kabel di bawah strip dan panel efek di kanan](/assets/img/wiki/mixer-sends.webp)

Pilih insert yang ingin Anda arahkan. Setiap strip lain lalu memiliki sakelar rute:

- Klik sakelar di strip lain untuk mengirim insert terpilih ke sana. Menyeret setelah mengaktifkan mengatur level send.
- `Ctrl`+klik mengarahkan ke insert itu saja.
- `Shift`+klik membuat send sidechain. `Ctrl+Shift`+klik membuatnya khusus sidechain.
- Klik kanan membuka pilihan yang sama sebagai menu.
- Untuk send pre-fader, klik kanan sakelar rute atau knob level send lalu centang `Send pra-fader (fader track ini tidak mengubahnya)`. Send itu lalu ditandai `PRE`.

Efek dengan input samping, seperti compressor, memiliki pemilih `Sidechain dari` yang mencantumkan insert yang bisa didengarkan. Memilih salah satunya membuatkan rutenya.

## Grup dan fader VCA

Grup Mixer dilipat dengan chevron-nya (atau `Alt`+klik untuk semua grup). Fader VCA menggerakkan level insert anggotanya selagi mereka tetap memiliki fader sendiri. Buat dari menu insert: di bawah Group, pilih `VCA › VCA baru dari yang dipilih`.

## Headroom dan over

Mixer menghitung dalam floating point 32-bit, jadi sebuah track atau Master bisa melewati 0 dB lalu turun lagi tanpa kerusakan. Batas atasnya ada di jalan keluar: kartu suara, serta ekspor WAV, FLAC, AIFF 16-bit atau 24-bit, MP3, OGG, dan M4A, memotong setiap sample di atas skala penuh tepat menjadi skala penuh. LYNX SHARE tidak memiliki soft clipper tersembunyi di Master, jadi over yang sampai ke output terdengar kasar, dan meter Master menjadi merah saat itu terjadi. WAV 32-bit float menyimpan over. Agar tetap bersih, sisakan beberapa dB headroom di Master: turunkan fader track, atau akhiri rantai Master dengan limiter.

## Merekam

Setiap insert memiliki tombol siaga rekam: titik di baris ikon di bawah strip-nya, dan tombol di samping kotak input panel efek. Dengan insert yang disiagakan, Rec dan Play merekam input audionya ke clip Playlist. Insert yang disiagakan tanpa input merekam audio yang di-routing ke dalamnya, pada posisi yang dipilih di menu kotak input (`Setelah EQ` secara bawaan), jadi Anda bisa mem-bounce sebuah insert sambil mendengarkan. `Shift+R` menyiagakan insert terpilih dan memulai rekaman dalam satu langkah. Lihat [Merekam](/wiki/recording/).

Saat Anda memilih input eksternal untuk insert yang juga merekam audio lain, LYNX SHARE bertanya apakah akan mengalihkannya ke `Hanya input eksternal`, sehingga take hanya berisi input itu. `Mixer › Perekaman ke disk › Selaraskan rekaman dengan latensi audio` di menu insert menyala secara bawaan. Jika dimatikan, take yang direkam ditempatkan tanpa kompensasi latensi sama sekali.

## Tombol

`Ctrl+L` dan `Ctrl+Shift+L` berarti seperti ini hanya saat Mixer sedang fokus.

| Perintah | Tombol | Fungsinya |
|---|---|---|
| Menautkan channel | `Ctrl+L` | Menautkan channel terpilih ke insert terpilih |
| Menautkan ke insert berurutan | `Ctrl+Shift+L` | Menautkan channel terpilih ke insert mulai dari yang terpilih |
| Memindahkan insert | `Alt+Left` / `Alt+Right` | Memindahkan insert terpilih |
| Ganti nama dan warna | `F2` | Mengganti nama dan warna insert terpilih |
| Solo | `S` | Men-solo insert terpilih |
| Solo dengan sumber | `Alt+S` | Men-solo insert terpilih dan insert yang mengumpannya |
| Menghapus insert | `Del` | Menghapus insert terpilih, setelah bertanya |
| Siaga dan rekam | `Shift+R` | Menyiagakan insert terpilih dan memulai rekaman |
| Membuka editor audio | `Ctrl+E` | Memuat Edison ke slot kosong pertama insert dan membukanya |
| Membuka editor audio dan merekam | `Shift+E` | Sama, siap merekam saat lagu diputar |

## Baik diketahui

- `Pengukur loudness di samping Master (LYNX)`, di `Opsi › Mixer`, menampilkan loudness jangka pendek dan terintegrasi (LUFS) serta true peak dari output Master, dengan tombol `Reset`.
- `Kompensasi juga otomasi fader dan rute (LYNX)`, di `Kompensasi delay plugin` pada menu insert, menyala di proyek baru. Ini pengaturan untuk seluruh proyek. Dengan plugin yang menambah latensi, ini memutar otomasi fader, pan, send, dan fader VCA selambat audio yang dipengaruhinya. FL Studio hanya menunda otomasi knob plugin, jadi proyek yang sama terdengar sedikit berbeda di sana. Proyek dari FL Studio dan proyek lama mematikannya, dan `Sama seperti FL` tidak mengubahnya.
- Plugin instrumen dengan beberapa output bisa memutar tiap output di insert-nya sendiri. Lihat [Plugin pihak ketiga](/wiki/plugins/).
- `Ctrl+L` melakukan hal berbeda di Channel rack dan di Mixer. Di rack ia memilih insert kosong. Di Mixer ia memakai insert terpilih.
- Sakelar rute muncul di strip lain, bukan di strip yang terpilih.
- Batasnya 500 insert per proyek dan hingga 25 slot efek per insert (bawaan FL Studio adalah 10). File `.flp` dan `.flm` membawa 10 slot FL, jadi ekspor `.flp` mencantumkan efek setelah slot 10 sebagai dibuang.
- `Jumlah slot efek pada track mixer baru`, di `Opsi › Pengaturan umum`, menentukan jumlah slot awal (1 sampai 25, bawaan 10) untuk insert yang Anda tambahkan.
- Rekaman Edison disimpan sebagai file WAV di folder proyek, bukan di dalam file proyek.
- Mixer Session di bawah grid clip hanya milik layout Clip-launch. Ia menampilkan insert yang sama dengan Mixer ini. Lihat [Layout](/wiki/layouts/).

## Terkait

- [Channel rack](/wiki/channel-rack/)
- [Merekam](/wiki/recording/)
- [Otomasi](/wiki/automation/)
- [Plugin pihak ketiga](/wiki/plugins/)
- [Instrumen dan efek](/instruments-and-effects/)
- [Meter loudness](/wiki/loudness-meters/)
- [Kirim ke perangkat outboard](/wiki/hardware-outputs/)
