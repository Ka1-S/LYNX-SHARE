---
source: 8bdc0bcf95
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![Jendela Recording menanyakan apa yang direkam: audio, not dan otomasi, semuanya, atau audio ke editor audio](/assets/img/wiki/record-dialog.webp)

Tombol rekam di transport, atau tombol `R`, menyalakan perekaman. Pada pertama kali, sebuah jendela menanyakan apa yang ingin Anda rekam. Audio masuk ke [Playlist](/wiki/playlist/) sebagai clip audio. Not masuk ke pattern saat ini. Kontrol yang Anda gerakkan menjadi otomasi.

## Merekam mikrofon atau instrumen

1. Buka `Opsi › Pengaturan audio...` dan pilih perangkat input.
2. Buka [Mixer](/wiki/mixer/) (`F9`) dan pilih insert kosong.
3. Klik kotak input di atas slot efek insert dan pilih sebuah input. Pasangan stereo muncul lebih dulu, channel tunggal ditandai `(mono)`.
4. Klik tombol siaga rekam di sebelah kotak input, atau titik di baris ikon di bawah strip insert.
5. Tekan `R` dan pilih `Audio, ke Playlist sebagai clip audio`.
6. Tekan play kalau pemutaran tidak mulai sendiri, lalu mainkan.
7. Tekan stop. Take-nya menjadi clip audio di Playlist.

`Shift+R` melakukan langkah 4 sampai 6 dengan satu tombol: menyiagakan insert terpilih, merekam hanya audio, dan memulai pemutaran. Tekan lagi untuk berhenti.

Insert yang disiagakan tidak memerlukan input. Tanpa input, ia merekam audio yang di-routing ke dalamnya (sample, instrumen, insert lain) pada posisi yang dipilih di menu kotak input, `Setelah EQ` secara bawaan, jadi Anda bisa mem-bounce sebuah insert ke clip sambil mendengarkan. Dengan input juga, take-nya berisi input dan audio yang di-routing sekaligus, seperti di FL Studio.

Saat Anda memilih input untuk insert yang merekam lebih dari input itu (channel lain yang mengirim ke sana juga direkam), LYNX SHARE bertanya, seperti FL Studio, apakah akan beralih ke `Hanya input eksternal`. Jawab `Ya` untuk merekam input itu saja pada insert tersebut.

## Perekaman audio satu klik

`Alat › Rekaman audio sekali klik` memulai take dalam satu langkah, seperti di FL Studio. Ia bekerja pada insert mixer yang dipilih. Jika Master dipilih atau tidak ada yang dipilih, ia mengambil insert pertama yang memiliki input, atau jika tidak ada, insert yang kosong.

| Perintah | Fungsinya |
|---|---|
| `Ke editor/perekam audio Edison` | Menaruh Edison di insert, diatur untuk merekam saat pemutaran dimulai, dan memulai pemutaran. Lihat [Mixer](/wiki/mixer/) |
| `Ke playlist sebagai clip audio` | Beralih ke mode Song, menyiagakan insert, menanyakan inputnya jika belum ada, dan memulai perekaman dan pemutaran. Insert yang sudah disiagakan merekam apa adanya |

## Yang ditawarkan jendela Recording

| Pilihan | Fungsinya |
|---|---|
| `Audio, ke Playlist sebagai clip audio` | Menyiagakan insert mixer terpilih dan menanyakan inputnya kalau belum memiliki |
| `Not dan otomasi` | Merekam not dari keyboard MIDI atau keyboard ketik, dan kontrol yang Anda gerakkan |
| `Semuanya` | Not, otomasi, dan audio dari insert yang disiagakan |
| `Audio, ke editor audio` | Merekam input ke editor audio baru selagi lagu diputar |

Centang `Jangan tanya lagi` untuk mempertahankan pilihan Anda. Setelah itu, klik kanan tombol rekam untuk filter rekaman: `Otomasi`, `Not`, `Audio`, `Clip`, dan `Tanyakan apa yang direkam saat rekaman dimulai` untuk memunculkan jendela itu lagi.

## Kotak input sebuah insert

![Mixer dengan insert 3 disiagakan dan kotak inputnya diatur ke input 1 dan 2](/assets/img/wiki/mixer-input.webp)

| Pengaturan | Fungsinya |
|---|---|
| `Sumber input audio` | Input perangkat yang diputar dan direkam insert ini, atau `(tidak ada)` |
| `Rekam` | Tempat take diambil: `Hanya input eksternal`, `Input eksternal dan mixer`, `Setelah efek`, `Setelah EQ`, `Setelah level dan panning` atau `Setelah track` |
| `Rekam juga input kering sebagai take kedua (LYNX)` | Menyimpan input yang belum diproses di samping take yang sudah diproses |
| `Monitor input eksternal` | `Mati`, `Saat disiagakan`, `Otomatis (saat disiagakan, tidak saat memutar)` atau `Aktif` |
| `Record safe (can't be armed)` | Melindungi insert agar tidak tersiagakan secara tidak sengaja |

## Merekam not

Not berasal dari keyboard MIDI, keyboard ketik (`Ctrl+T`) atau keyboard sentuh, dan masuk ke channel terpilih di pattern saat ini. Lihat [Controller MIDI](/wiki/midi-controllers/).

- `Campur not rekaman` (`Ctrl+B`) menentukan antara overdub dan replace. Aktif, not baru bergabung dengan not pattern. Mati, not lama pada channel yang direkam dihapus.
- `Kuantisasi not rekaman ke snap global` ada di opsi rekaman.
- `Input per langkah` (`Ctrl+E`) bekerja saat berhenti: setiap not yang Anda mainkan masuk ke pattern, satu langkah snap demi satu. Seperti di FL Studio, `Numpad *` melompati satu step (jeda) dan `Numpad /` mundur satu step. Tahan sebuah not dan tekan `Numpad *` untuk memperpanjangnya satu step setiap kali. Pedal sustain juga melompati satu step. Lihat [Step edit](/wiki/piano-roll/#step-edit-enter-notes-one-by-one).
- `Tangkap MIDI` (`Ctrl+Shift+Alt+R`) memasukkan not yang baru saja Anda mainkan ke pattern, walaupun perekaman sedang mati. Lihat [Menangkap apa yang baru Anda mainkan](#capture-what-you-just-played).
- Pedal sustain (CC 64) dan pedal sostenuto (CC 66) menahan not yang Anda mainkan, dan not yang direkam bertahan sampai pedal dilepas. Channel Layer meneruskan pedal ke channel-channelnya. Dengan `Pedal kaki mengatur akhir not` dimatikan di `Opsi › Pengaturan MIDI...`, pedal diteruskan ke plugin sebagai kontroler.
- Di mode Song, not yang direkam ke clip pattern yang lebih panjang daripada patternnya tetap berada di tempat Anda memainkannya, dan pattern bertambah panjang. Take tidak dilipat kembali ke atas bar pertama pattern. Dengan `Clip pattern yang diregangkan mengulang pattern-nya (LYNX)` menyala, hanya not yang dimainkan di atas bar yang sudah berisi not yang masuk ke loop.

Kontrol yang Anda gerakkan saat merekam ditulis sebagai clip otomasi dalam mode Song dan sebagai event pattern dalam mode Pattern. Lihat [Otomasi](/wiki/automation/).

## Opsi rekaman

Opsinya ada di `Opsi › Rekaman` dan di menu klik kanan tombol rekam.

| Perintah | Tombol | Fungsinya |
|---|---|---|
| `Hitungan awal` | `Ctrl+P` | Off, 1 bar, 2 bar, atau 4 bar metronom sebelum rekaman dimulai. `Ctrl+P` beralih antara off dan panjang yang terakhir Anda pilih. Pilihan ini tersimpan saat Anda menutup program; instalasi baru dimulai dengan 1 bar, seperti FL Studio |
| `Metronom` | `Ctrl+M` | Klik selama memutar |
| `Tunggu not pertama untuk mulai` | `Ctrl+I` | Rekaman menunggu sampai Anda bermain |
| `Rekam berulang` | tidak ada | Rekaman berulang, bukan berjalan terus |
| `Audio: punch in/out di region loop` | tidak ada | Memutar melewati region loop dan hanya menyimpan audio di dalamnya |
| `Audio: pre-roll` dan `post-roll` | tidak ada | Off, 1, 2, atau 4 bar diputar sebelum punch-in dan sesudah punch-out |
| `Rekam memulai pemutaran` | tidak ada | Menyalakan perekaman juga menekan play |
| `Batalkan siaga insert saat rekaman berhenti` | tidak ada | Insert yang disiagakan dilepas setelah setiap take |

`Latensi rendah saat merekam` ada di menu klik kanan tombol rekam dan di menu insert Mixer di bawah `Perekaman ke disk`. Secara bawaan mati. Selama insert yang memiliki input sedang disiagakan, atau monitoring-nya `Aktif`, efek yang menambah latensi di jalurnya menuju Master dilewati. Ini hanya mengubah apa yang Anda dengar: insert tetap memakai semua efeknya saat take diambil setelah efek-efek itu, misalnya dengan `Setelah efek`. Efeknya kembali saat insert dilepas dari siaga.

`Selaraskan rekaman dengan latensi audio` (FL Studio: Latency compensation) ada di menu `Perekaman ke disk` yang sama dan menyala secara bawaan, seperti di FL Studio. Ia menggeser tiap take mundur sebesar round trip perangkat audio, nilai `Penyesuaian halus (sample)` pada pengaturan audio, dan kompensasi delay plugin. Matikan untuk mempertahankan take di tempat ia direkam.

`Alat › Batalkan perekaman` membuang apa yang ditulis putaran rekaman saat ini (not, otomasi, dan take audionya) dan mematikan perekaman. Pemutaran terus berjalan dan insert yang disiagakan tetap siaga.

## Merekam ke slot clip

Dalam [Clip-launch layout](/wiki/layouts/), take bisa masuk ke grid clip, bukan ke Playlist, seperti di Ableton Live.

- Siagakan sebuah track dengan tombol siaganya di mixer Session. Slot kosongnya lalu menampilkan tombol rekam bulat sebagai ganti kotak stop. Klik salah satu untuk merekam ke slot itu.
- `Rekaman Sesi`, di bawah grid, merekam track yang disiagakan ke scene terpilih. Selama clip mereka diputar, not baru ditambahkan ke dalamnya (overdub).
- `Durasi rekaman tetap`, di menu slot kosong, mengakhiri rekaman ke slot setelah 1 bar atau lebih, dan clip terus diputar. `Mati` merekam sampai Anda berhenti.

## Rekam loop dan take

Dengan `Rekam berulang` aktif, perekaman berulang di region loop dalam mode Song, atau di pattern dalam mode Pattern. Saat mati, perekaman terus berjalan lurus.

Setiap putaran rekam loop audio mendarat di track Playlist kosong berikutnya, dan track-track itu membentuk sebuah grup. Dua sakelar di menu `Perekaman ke disk` Mixer menentukan hal ini, keduanya aktif secara bawaan seperti di FL Studio: `Kelompokkan take rekaman loop` memasukkan putaran berikutnya ke grup putaran pertama, dan `Beri nama track playlist otomatis` memberi mereka nama dan warna track putaran pertama. Keduanya berlaku selama `Buat clip audio otomatis` aktif. `Campur not rekaman` menentukan apa yang diputar setelah Anda berhenti: mati me-mute setiap putaran, aktif memutar semuanya. Klik kanan sebuah track dalam grup dan pilih `Buat comp dari take ini` untuk menyusun satu take dari putaran-putaran itu. `Setelah rekam loop, hanya putaran terakhir yang diputar` di opsi rekaman kembali ke satu track.

## Klik dan hitungan awal

### Metronom

Tombol metronom di toolbar (atau `Ctrl+M`) berbunyi klik di setiap ketukan selama lagu diputar. Ketukan pertama setiap bar berbunyi dua semiton lebih tinggi.

Klik kanan tombolnya untuk memilih suara: `Hi-hat`, `Tik`, `Bip`, `Cowbell` atau `Pulse`. Jika FL Studio terpasang, sample klik miliknya yang dipakai; jika tidak, LYNX SHARE memainkan suara dengan panjang dan level yang sama. Volumenya ada di `Opsi › Volume metronom`. Klik tidak pernah ikut dalam ekspor atau bounce.

Untuk mengirim klik hanya ke headphone, atau lewat insert lain, buka `Opsi › Pengaturan audio...` dan atur `Track metronom` di bagian Mixer. `---` berarti Master.

Di Clip-launch layout, menu yang sama juga memiliki `Aktif hanya saat merekam`.

Belum ada aksen per ketukan dan belum ada subdivisi.

### Hitungan awal

Hitungan awal (count-in) memberi Anda beberapa bar klik sebelum rekaman dimulai, supaya Anda bisa merasakan tempo.

1. Klik tombol count-in, atau klik kanan padanya, dan pilih `1 bar`, `2 bar` atau `4 bar` (atau `Mati`). `Ctrl+P` beralih antara off dan panjang yang terakhir Anda pilih.
2. Tekan Record, lalu Play.
3. Klik berbunyi selama count-in walaupun metronom mati, lalu rekaman dimulai tepat di bar berikutnya. Count-in 1 bar pada 120 BPM dalam 4/4 adalah empat klik dan 2 detik.

Panjang count-in tepat sampai ke sample, dan take ditempatkan dengan tepat, jadi audio yang direkam duduk pas di grid.

### Pengait count-in: bermain sedikit lebih awal

Anda sering mulai sedikit terlalu cepat. Dengan pengait menyala, not yang dimainkan sesaat sebelum ketukan satu dipindahkan ke ketukan satu, bukan mendarat sebelum awal lagu. Not yang dimainkan selama count-in tidak dibuang.

Klik kanan tombol rekam dan buka `Not yang dimainkan tepat sebelum awal ditaruh di awal`:

| Pilihan | Not sampai sependek ini sebelum awal dipindahkan ke awal |
|---|---|
| `Mati (pertahankan waktu aslinya)` | tidak ada yang dipindahkan |
| `Not 1/32` | satu not 1/32 |
| `Not 1/16` | satu not 1/16 (bawaan) |
| `Not 1/8` | satu not 1/8 |
| `Not 1/4` | satu not seperempat |

Not yang lebih awal tetap di tempat sebenarnya. Dalam mode Song, not yang dimainkan sebelum awal lagu dibuang. Dalam mode Pattern, not yang lebih awal mengambil tempatnya di loop pattern, seolah pattern sudah diputar sebelumnya. Not yang Anda tahan melewati awal berakhir di akhir loop. Pengait ini hanya berlaku untuk not, bukan audio.

## Mendengar diri sendiri saat merekam

Monitoring berarti mendengar input (mikrofon atau gitar Anda) lewat speaker atau headphone selagi Anda bermain. Pakai headphone, kalau tidak mikrofon akan menangkap suara speaker.

### Pilih kapan Anda mendengarnya

Setiap insert mixer memiliki pengaturan monitor. Klik kanan kotak input insert di [Mixer](/wiki/mixer/) dan lihat di bawah `Monitor input eksternal`:

| Mode | Anda mendengar input |
|---|---|
| `Mati` | tidak pernah |
| `Saat disiagakan` | selama insert disiagakan. Ini bawaan untuk insert baru |
| `Otomatis (saat disiagakan, tidak saat memutar)` | saat insert disiagakan dan Anda sedang merekam atau berhenti, tetapi tidak saat lagu diputar tanpa merekam |
| `Aktif` | selalu |

Perintah `Monitor input aktif/nonaktif (track mixer terpilih)` mengalihkan insert terpilih antara `Aktif` dan mode sebelumnya. Perintah ini tidak memiliki tombol secara bawaan; tetapkan satu di [Shortcuts](/wiki/shortcuts/) atau jalankan dari command palette. Sebuah hint memberi tahu mode barunya. Proyek yang disimpan sebelum `Saat disiagakan` menjadi bawaan tetap memakai pengaturan `Otomatis`-nya.

Jika Master memiliki input dan sebuah insert dengan channel yang sama juga memiliki, Anda akan mendengar input itu dua kali. LYNX SHARE memperingatkan Anda saat Anda mengaturnya begitu.

### Jaga delay tetap kecil

Yang Anda dengar adalah input setelah melewati efek-efek insert. Efek yang butuh waktu untuk bekerja (beberapa compressor, EQ linear-phase, plugin yang melihat ke depan) menambah delay. Bernyanyi dengan delay itu sulit.

Nyalakan `Latensi rendah saat merekam (melewati efek yang menambah latensi pada insert yang siap rekam atau dimonitor)`. Ada di menu klik kanan tombol rekam dan di menu insert Mixer di bawah `Perekaman ke disk`. Secara bawaan mati. Selama menyala:

- Insert yang disiagakan, atau yang monitoring-nya `Aktif`, melewati efek yang menambah latensi, jadi Anda mendengar input Anda hampir tanpa delay.
- Efek yang dilewati menampilkan lampu kuning. Arahkan kursor ke sana dan hint menyebutkan berapa milidetik yang ia tambahkan.
- Efeknya kembali saat Anda melepas siaga insert.

Ini mengubah apa yang Anda dengar, bukan apa yang direkam. Jika take diambil setelah efek (misalnya `Setelah efek`), take tetap memuat efek itu.

Kecilkan juga ukuran buffer di `Opsi › Pengaturan audio...` sejauh komputer Anda sanggup; lihat [Pengaturan audio](/wiki/audio-setup/). Saklar latensi rendah LYNX SHARE adalah satu saklar global, bukan flag per track seperti di FL Studio.

## Punch dan rekam loop

### Punch in dan out: memperbaiki satu frasa

Punching memungkinkan Anda mengganti satu bagian take tanpa menyentuh sisanya. Putar lagu, dan hanya audio di dalam sebuah region yang disimpan.

1. Atur region loop di [Playlist](/wiki/playlist/) di atas bagian yang mau diulang.
2. Di menu klik kanan tombol rekam, nyalakan `Audio: punch in/out di region loop (diputar melewatinya, hanya region yang disimpan)`. Tombol punch di toolbar melakukan hal yang sama.
3. Opsional: atur `Audio: pre-roll (diputar sebelum punch-in atau posisi awal)` dan `Audio: post-roll (diputar setelah punch-out, lalu berhenti)` ke Off, 1, 2 atau 4 bar. Pre-roll membuat Anda bisa mendengar musiknya sebelum Anda masuk.
4. Siagakan sebuah insert, lalu tekan Record dan Play.

Lagu diputar sampai region. Clip audio yang Anda dapat persis sebesar region, tidak lebih satu sample pun, dan perekaman berhenti sendiri setelah post-roll.

Titik punch adalah ujung-ujung region loop; belum ada marker punch terpisah.

Punch dan rekam loop bekerja bersama: punch region loop dan nyalakan `Rekam berulang` untuk mendapat beberapa kesempatan pada satu frasa; lihat [Rekam loop dan take](#loop-recording-and-takes). Saklar `Hitungan awal` juga berlaku; lihat [Klik dan hitungan awal](#click-and-count-in).

## Menangkap apa yang baru Anda mainkan

Anda iseng bermain keyboard, memainkan sesuatu yang bagus, dan sadar perekaman sedang mati. `Tangkap MIDI` mengembalikannya. LYNX SHARE menyimpan not yang Anda mainkan, jadi tidak hilang.

Jalankan dari entri `Tangkap MIDI: not yang baru dimainkan tanpa merekam ke pattern` di menu klik kanan tombol rekam, atau tekan `Ctrl+Shift+Alt+R`. Ini bekerja dengan keyboard MIDI, keyboard ketik, dan keyboard sentuh.

### Ke mana not pergi

| Layout | Not masuk ke |
|---|---|
| Mode Pattern dan Song | pattern saat ini, di tempat Anda memainkannya |
| [Clip-launch layout](/wiki/layouts/) dengan grid clip terlihat | track yang disiagakan (atau track terpilih di grid jika tidak ada yang disiagakan). Jika track itu memutar sebuah clip, not ditambahkan ke clip itu. Jika tidak, clip baru dimulai di slot scene terpilih dan langsung diluncurkan |

Sebuah hint menyebutkan berapa not yang tertangkap, atau `nothing to capture (play some notes first, without recording)`. Satu kali `Ctrl+Z` membatalkan seluruh tangkapan.

### Tempo di grid clip

Jika transport berhenti saat Anda menangkap di grid clip, LYNX SHARE membaca tempo dari frasa yang Anda mainkan, seperti Ableton Live. Ia butuh setidaknya tiga not; kalau kurang, tempo proyek tetap. Dalam mode Pattern dan Song tempo tidak pernah diubah.

### Baik diketahui

- `Tangkap otomasi` (di menu yang sama) melakukan hal yang sama untuk gerakan knob dan fader yang baru saja Anda buat: gerakan itu menjadi otomasi.

## Comp take terbaik

Comping berarti menyusun satu performa bagus dari beberapa take. Nyanyikan satu bait empat kali, lalu simpan baris terbaik dari tiap putaran. LYNX SHARE melakukannya dengan take lane, dan hasilnya adalah track audio biasa.

### Taruh take di lane

Rekam dengan `Rekam berulang` menyala (lihat [Rekam loop dan take](#loop-recording-and-takes)). Setiap putaran mendarat di track Playlist-nya sendiri, dan track-track itu membentuk sebuah grup. Klik kanan salah satunya dan pilih `Buat comp dari take ini`.

Sebuah track comp baru muncul di atas grup. Awalnya ia memutar putaran terakhir. Track-track grup menjadi take lane, bernama seperti `Vocal (take 1)`, `Vocal (take 2)`, dan di-mute: hanya track comp yang diputar. Perintahnya abu-abu kalau grup tidak memiliki audio atau sudah memiliki comp.

### Pilih potongan: dua cara

Pakai yang terasa lebih nyaman. Keduanya melakukan hal yang sama.

- **Swipe.** Seret melintasi badan clip pada take lane, di atas bagian yang Anda suka. Rentangnya ditampilkan selagi Anda menyeret, dan masuk ke track comp saat Anda melepas. Tahan `Alt` untuk menyeret tanpa snap. Tepi clip dan `Ctrl` tetap berfungsi seperti biasa (ubah ukuran, salin).
- **Pilih, lalu kirim.** Buat seleksi waktu di Playlist, klik kanan take lane dan pilih `Kirim pilihan waktu ke comp`. Waktu yang dipilih masuk ke comp, clip lane mana pun yang Anda klik.

Men-swipe bagian lane yang take-nya tidak memiliki clip audio akan mengosongkan comp di situ. Setiap swipe adalah satu langkah undo, jadi `Ctrl+Z` membatalkan pilihan yang salah.

### Sambungan tanpa klik

Di tempat comp berpindah dari satu take ke take lain, kedua potongan tumpang tindih 5 ms dengan crossfade equal-power (kedua gain mengikuti sinus dan kosinus), jadi tidak ada bunyi klik. Jika sebuah take tidak memiliki audio setelah titik pindah, fade dipendekkan agar muat.

### Dengarkan satu take

Setiap take lane memiliki tombol audisi kecil di kiri baris track-nya. Klik dan lane itu diputar menggantikan comp. Klik lagi untuk kembali. Hanya satu lane yang diaudisi sekali waktu, dan tidak ada yang tersimpan karenanya.

### Selesai

Kalau sudah puas, klik kanan sebuah track grup dan pilih `Ratakan comp (menyimpan yang diputar, menghapus lajur take)`. Track comp mempertahankan clip-nya dan lane-nya hilang. Sebelum itu Anda masih bisa berubah pikiran.

Potongan comp adalah clip audio biasa, jadi tersimpan di `.lynx` dan `.flp` seperti clip lain. Menulis take lane kembali ke `.als` belum dikerjakan, jadi set yang diekspor hanya memuat comp sebagai clip.

## Tempat rekaman disimpan

- Proyek yang tersimpan menyimpan take-nya di `Audio/Recorded`, di sebelah file proyek.
- Proyek yang belum disimpan merekam ke `LYNX/Recordings` di folder Music-mu.
- Take berupa file WAV pada sample rate perangkat audio, 16 bit, 24 bit, atau 32 bit float. Format (`Format file`) dan nama take diatur di bawah `Rekaman` di `Opsi › Pengaturan audio...`.
- `Buka folder rekaman` ada di menu klik kanan tombol rekam. `File › Hapus rekaman tak terpakai dan simpan...` menghapus take yang tidak lagi dipakai proyek.

## Baik diketahui

- Insert yang disiagakan tanpa input tidak merekam apa pun. LYNX SHARE memberitahu Anda dan menunjuk ke kotak input.
- Perekaman menolak mulai kalau drive memiliki ruang kurang dari 30 detik, dan memperingatkan di bawah 10 menit.
- `Opsi › Rekam audio input` merekam dua channel input pertama ke insert baru saat tidak ada yang disiagakan.
- Di macOS, sistem meminta akses mikrofon pada pertama kali Anda merekam.
- Kalau LYNX SHARE tertutup saat merekam, saat dijalankan berikutnya program menawarkan untuk menaruh take yang dipulihkan di Playlist.

## Terkait

- [Pengaturan audio](/wiki/audio-setup/)
- [Mixer](/wiki/mixer/)
- [Otomasi](/wiki/automation/)
- [Controller MIDI](/wiki/midi-controllers/)
- [Pemecahan masalah](/wiki/troubleshooting/)
- [Memainkan synth hardware](/wiki/hardware-synth/)
- [Tips performa](/wiki/performance-tips/)
