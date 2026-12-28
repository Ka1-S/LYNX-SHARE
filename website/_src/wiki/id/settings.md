---
source: d48e28015d
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![Halaman General di jendela Settings, dengan tab halaman di bagian atas](/assets/img/wiki/settings-general.webp)

Jendela Settings memiliki sembilan halaman: MIDI, Audio, General, Files, Theme, Project, dan Info dengan urutan FL Studio, lalu halaman milik LYNX SHARE sendiri, Ableton Link dan LYNX extras. Versi dengan Downloader menambahkan halaman Downloader. Project dan Info milik proyek yang terbuka dan disimpan bersamanya; halaman lainnya milik program. Setiap halaman memiliki entrinya sendiri di bagian atas menu `Opsi`.

## Mengubah pengaturan

1. Buka menu `Opsi` dan pilih sebuah halaman, misalnya `Pengaturan umum...`.
2. Klik tab lain di bagian atas untuk pindah ke halaman lain.
3. Ubah pengaturannya. Berlaku seketika, kecuali bahasa dan font antarmuka, yang berlaku saat LYNX SHARE dijalankan ulang.
4. Untuk memulai ulang sebuah halaman, klik `Atur ulang halaman ini` di bagian bawah jendela lalu konfirmasi. `Urungkan` mengembalikannya selama beberapa detik. Yang membuat pengaturan itu milik Anda tetap ada: bahasa dan gaya layout, perangkat audio dan MIDI, tautan kontroler, dan preset tema yang Anda simpan. Halaman Project, Info, dan Files tidak memiliki reset.

`F10` membuka halaman MIDI dan `F11` halaman Info.

## Audio

`Opsi › Pengaturan audio...`. Driver, perangkat, sample rate, ukuran buffer, dan perekaman. [Pengaturan audio](/wiki/audio-setup/) menjelaskan halaman ini. Di bawah `Rekaman`, `Format file` kini juga menawarkan `WAV 16 bit (laju sample perangkat)`.

## MIDI

![Halaman MIDI: perangkat input, perangkat output dengan sinkronisasi master, dan sinkronisasi eksternal](/assets/img/wiki/settings-midi.webp)

`Opsi › Pengaturan MIDI...`

| Pengaturan | Fungsinya |
|---|---|
| Input devices | Setiap perangkat bisa dimatikan, mendengarkan hanya satu channel MIDI, dan memainkan channel tetap di Channel rack, bukan yang terpilih |
| `Jenis kontroler` | Untuk tiap perangkat input: `Deteksi otomatis`, `Pengontrol generik`, atau profil kontroler, seperti Mackie Control. Baris di sampingnya menyebut port yang menerima lampu dan layar |
| `Pengontrol MPE` | Di akhir daftar channel MIDI sebuah perangkat. Tiap not datang dengan bend, timbre, dan tekanannya sendiri. Kotak kedua mengatur channel anggota |
| `Segarkan daftar perangkat` | Mencari perangkat lagi, dan membaca profil kontroler Anda lagi |
| `Folder profil pengontrol` | Membuka folder untuk profil kontroler Anda sendiri (`*.lynxctl`) |
| `Kirim sinkronisasi master` | Mengirim MIDI clock dengan Song Position Pointer, atau MIDI Time Code, ke perangkat output. `Offset (ms)` mengirimnya lebih lambat atau lebih awal |
| `Kirim all notes off` | Mengirim all notes off ke perangkat saat init dan setelah ekspor |
| `Sinkronisasi clock eksternal` | LYNX SHARE mengikuti MIDI clock dari input yang dipilih: tempo, start, continue, stop, dan posisi |
| `Velocity` | Untuk not dari perangkat MIDI: seperti dimainkan, lembut, keras, atau tetap |
| `Channel mode performance` | Not pada channel ini meluncurkan clip Playlist dalam mode Performance |
| `Lompatan marker song` | Not pada channel ini memindahkan lagu ke sebuah marker, bukan dimainkan |
| `Pickup (mode takeover)` | Kontroler baru menggerakkan parameter setelah mencapai nilainya saat ini |
| `Pedal kaki mengatur akhir not` | Menyala secara bawaan: pedal sustain dan sostenuto menahan not. Jika dimatikan, pedal diteruskan ke plugin |
| `Gunakan pengontrol game` | Game controller menjalankan transport dan bisa ditautkan seperti kontroler MIDI. Mati secara bawaan |
| Links | Tautan kontroler proyek ini, lalu yang global, dengan `Hapus tautan` dan `Hapus semua` |

## General

`Opsi › Pengaturan umum...`

| Pengaturan | Fungsinya |
|---|---|
| `Gaya tata letak` | Layout Pattern (bawaan), layout Clip-launch, atau layout Simple |
| `Template bawaan`, `Proyek saat mulai` | Template yang terbuka dengan `File › Baru`, dan apa yang terbuka saat start: `Proyek kosong`, `Template bawaan`, atau `Proyek terakhir digunakan`. `File › Simpan sebagai template...` menambahkan milik Anda sendiri |
| `Clip sesi dari set Live` | Tempat clip sesi dari set Live yang diimpor: grid clip, atau Playlist setelah aransemen |
| `Bahasa`, `Font antarmuka` | Berlaku pada start berikutnya. Daftar font menampilkan setiap font dengan hurufnya sendiri |
| `Ukuran antarmuka`, `Jarak menu` | Skala seluruh antarmuka, dan menu yang ringkas atau lapang |
| `Bentuk gelombang` | Bersih (warna clip) atau warna spektral, opsional dengan channel stereo terpisah |
| `Nama not`, `Tuts hitam` | Nama Inggris, Jerman, atau solfegio, dengan kres atau mol |
| `Gaya plugin` | Tampilan jendela plugin bawaan: otomatis, atau satu gaya untuk setiap plugin |
| `Animasi`, `Laju animasi` | Animasi antarmuka, dan seberapa sering playhead dan meter bergerak |
| `Animasi lebih lambat saat LYNX SHARE di latar belakang` | Windows dan macOS: selama program lain memegang fokus, playhead dan meter bergerak paling banyak 30 kali per detik (aktif secara bawaan; menghemat CPU) |
| `Gambar dengan GPU (Direct2D)` | Matikan kalau driver grafis crash atau layar berkedip |
| Startup | Splash screen, suara pembuka, dan mencari plugin baru di latar belakang pada setiap start |
| Editing | Keyboard ketik ke piano, membiarkan editor channel tetap terbuka, mengingat waktu seek, me-loop clip pattern yang di-stretch |
| `Lepaskan semua plugin baru` | Menyala: jendela plugin yang Anda tambahkan terbuka terpisah, di atas panel. Mati (bawaan): terbuka menempel di jendela utama |
| `Lukisan monofonik di piano roll` | Menyala: alat Paint mengganti not di bawah tiap not baru, dan Shift melukis di atasnya. Mati: kebalikannya |
| `Pilih modul tertaut secara otomatis` | Memberi fokus pada jendela plugin akan memilih track mixer-nya. Menyala secara bawaan |
| `Nonaktifkan prioritas keyboard ketik secara bawaan` | Untuk plugin yang Anda tambahkan sesudahnya. Mati secara bawaan |
| `Tingkat urungkan maksimum` | 25 sampai 1000 |
| `Kelola pesan` | Di bawah `Petunjuk dan peringatan`. Pesan yang dicentang ditampilkan. Hapus centang satu pesan untuk melewati pertanyaannya |
| Backup | Seberapa sering salinan cadangan disimpan, berapa yang disimpan per proyek, dan `Buka folder cadangan`. `Tanyakan nama dan lokasi saat menyimpan proyek baru (jendela Simpan sebagai FL)` menyalakan lagi jendela Save as setelah `Jangan tampilkan ini lagi` |
| `Jalankan plugin di proses terpisah` | Plugin yang crash tidak menjatuhkan LYNX SHARE. Mati secara bawaan |
| `Ganti plugin yang hilang dengan padanan LYNX SHARE` | Menyala secara bawaan. Saat proyek memakai plugin pihak ketiga yang tidak terinstal, pengganti dari LYNX SHARE dimuat dengan pengaturan yang sesuai jika ada. Proyek tetap menyimpan plugin aslinya dan memakainya lagi setelah terinstal |
| `Batasi jumlah editor plugin yang terbuka` | Paling banyak 25 jendela editor plugin tetap terbuka. Menyala secara bawaan |
| `Laporan crash` | Tanya setelah crash atau freeze (bawaan), selalu kirim, atau jangan pernah kirim |
| `Periksa pembaruan secara otomatis` | Pemeriksaan pembaruan saat start, dengan `Periksa sekarang`. Jika pemeriksaan otomatis terakhir gagal, satu baris di bawahnya menyebutkan kapan dan mengapa |
| `Mode offline (tanpa koneksi jaringan sama sekali)` | Tidak ada pemeriksaan pembaruan, unggahan laporan crash, unduhan model, atau sesi live, sejak Anda menyalakannya dan di setiap start. Judul jendela menampilkan `(offline)`, dan tautan web disalin alih-alih membuka browser Anda. `LYNX_OFFLINE=1` atau `--offline` menyalakannya untuk satu kali jalan |

## Theme

`Opsi › Tema (warna, latar belakang)...`

| Pengaturan | Fungsinya |
|---|---|
| Kotak tema | Memilih preset. `Impor...` dan `Ekspor...` membaca dan menulis file `.lynxtheme`, `Simpan preset...` menyimpan tema saat ini, `Tema bawaan` mengembalikan tema bawaan |
| `Warna aksen`, `Latar belakang`, `Ruang kerja` | Tiga warna sebuah tema. Warna workspace bisa mengikuti latar belakang secara otomatis |
| Gambar workspace | PNG, JPEG, atau GIF di belakang jendela, dengan `Penyesuaian gambar`, `Opasitas gambar`, dan `Gelapkan gambar` |
| Startup sound | Suara Anda sendiri sepanjang 30 detik atau kurang, atau suara bawaan LYNX SHARE (`Suara bawaan`) |

## Files

`Opsi › Pengaturan file (folder pencarian)...`

| Pengaturan | Fungsinya |
|---|---|
| Search folders for missing samples | Jendela Missing files mencari sendiri di folder ini dan subfoldernya |
| Browser folders | Ditampilkan di daftar folder Browser, dan juga dicari untuk sample yang hilang |
| Plugin folders | Dipindai untuk plugin oleh `Opsi › Pindai plugin` |

## LYNX extras

`Opsi › Ekstra LYNX...`. Tambahan milik LYNX SHARE sendiri di satu tempat. Beberapa yang hanya mengubah tampilan menyala secara bawaan, begitu pula beberapa tambahan kecil: file MIDI yang dijatuhkan ke Playlist menjadi clip pattern, pegangan gain clip tetap terlihat, proyek Clip-launch baru mendapat satu track mixer untuk setiap track, daftar Recent dan satu baris per plugin di daftar plugin, pratinjau MIDI, Tab completion dan Recent downloads di Browser, dan di layout Clip-launch audio yang dijatuhkan mengikuti tempo. Dua yang menyala mengubah suara: clip pattern yang di-stretch mengulang pattern-nya, dan di layout Simple loop yang dijatuhkan mengambil tempo dan kunci yang ditemukan di audionya. Sisanya mati. **FL-exact** mematikan semua ekstra kecuali dua yang juga dimiliki FL Studio: Esc menutup jendela yang sedang fokus, dan start page. **Recommended** mengembalikan masing-masing ke bawaannya. Setiap sakelar adalah pengaturan yang sama dengan di menu atau halaman yang disebut barisnya, dan baris setiap yang menyala secara bawaan menyebutkannya.

| Pengaturan | Fungsinya |
|---|---|
| `Pengukur loudness di samping Master (LYNX)` | Loudness jangka pendek dan terintegrasi (LUFS) serta true peak Master, dengan tombol Reset |
| `Tampilkan hanya insert yang dipakai` | Menyembunyikan insert Mixer yang tidak dipakai apa pun |
| `Simpan tautan ke insert yang dihapus, berwarna abu-abu (LYNX)` | Menghapus insert mempertahankan tautan yang masuk ke dalamnya, sehingga bisa disambungkan lagi |
| `Grup Mixer mengikuti Playlist (LYNX)` | Grup Mixer mencerminkan grup track Playlist |
| `Jalur otomasi` | Otomasi bisa berada di lajur di bawah track Playlist |
| `Penggaris: birama lagu (LYNX)` | Penggaris Piano roll menampilkan nomor bar dari tempat di lagu di mana pattern itu diputar |
| `Tampilkan nilai kontrol di dekat mouse saat diarahkan ke atasnya (LYNX)` | Nilai tampil di samping kursor, bukan hanya di bilah petunjuk |
| `Setelah rekam loop, hanya putaran terakhir yang diputar` | Putaran sebelumnya tetap berada di bawahnya, dibisukan |
| `W menampilkan atau menyembunyikan jendela perangkat yang dipilih` | Sebuah tombol untuk tampilan Device |
| `Memilih perangkat akan memilih insert-nya di Mixer` | Mixer mengikuti perangkat yang dipilih di tampilan Device |
| `Gunakan pengontrol game` | Sakelar yang sama dengan yang ada di halaman MIDI |
| `Menyeret kepala track memindahkan track (LYNX)` | Menyala. Seret biasa pada header track Playlist memindahkan track. Jika mati, hanya `Alt`+seret yang melakukannya, seperti di FL Studio |
| `Ctrl+V pastes files copied in the file manager (LYNX)` | Menyala. File audio atau MIDI yang disalin di file manager ditempel seperti jika dijatuhkan: di Playlist, Channel rack, atau Browser |
| `Seret slot efek ke insert lain untuk menyalinnya (LYNX)` | Menyala. Nama slot yang diseret keluar dari panel efek ke sebuah strip menyalin efek beserta pengaturannya |
| `Simpan sebagai dan Simpan ke folder proyek baru memakai jendela Simpan sebagai (LYNX)` | Mati. Save as pada proyek yang sudah disimpan memakai jendela Save as, bukan dialog file |
| `Shift+drag a selected channel's volume or pan knob: every selected channel follows (LYNX)` | Menyala. Dengan beberapa channel terpilih di Channel rack, knob bergerak di masing-masing channel itu |
| `Knob dan saklar bisu sebuah channel yang dipilih mengubah semua channel yang dipilih (LYNX)` | Mati. Sama, tetapi tanpa `Shift`, juga untuk reset dan sakelar mute, seperti di mixer Ableton Live |
| `Unduhan terbaru di Browser (LYNX)` | Menyala. Browser mencantumkan file audio yang masuk ke folder Downloads-mu, masing-masing dengan tombol `Analisis`, dan sebuah pemberitahuan menawarkan untuk menganalisis yang baru. Lihat [Browser](/wiki/browser/#recent-downloads) |
| `Audio yang dijatuhkan di tata letak Clip-launch mengikuti tempo` | Menyala. Audio yang dijatuhkan di layout Clip-launch diwarp ke tempo proyek (Auto-warp), dalam langkah undo yang sama dengan penjatuhannya |
| `Audio yang dijatuhkan ke Playlist mengikuti tempo (tata letak Pattern, LYNX)` | Mati. Sama di layout Pattern, tempat FL Studio membiarkan clip yang dijatuhkan apa adanya |

## Project

![Halaman Project: pengaturan waktu, groove dan tuning, timebase, dan opsi Playlist](/assets/img/wiki/settings-project.webp)

`Opsi › Pengaturan proyek (tempo, birama)...`

| Pengaturan | Fungsinya |
|---|---|
| `Pengaturan waktu` | Pembagian waktu (beat per bar, step per beat) atau birama tradisional (pembilang dan penyebut) |
| `Tempo`, `Beat per bar` | Tempo proyek dan jumlah beat dalam satu bar |
| `Swing`, `Master pitch` | Jumlah swing global dan master pitch dalam cent |
| `Crossfade otomatis` | Clip audio yang bertumpuk pada satu track di-crossfade sepanjang tumpukannya |
| `Fade default`, `Crossfade default` | Di bawah `Fade dan crossfade clip`: panjang dan bentuk fade yang ditambahkan LYNX SHARE (5 ms, kurva S atau lurus) dan crossfade-nya (10 ms, kurva S atau equal power). Ini pengaturan Anda, bukan milik proyek |
| `Clip audio yang diimpor dan dijatuhkan mendapat fade in dan fade out (LYNX)`, `Clip audio rekaman mendapat fade in dan fade out (LYNX)`, `Pemotongan memberi kedua potongan fade di titik potong (LYNX)` | Mati secara bawaan, karena FL Studio tidak memiliki satu pun dari itu. Semuanya juga ada di LYNX extras |
| `Crossfade pada potongan` | Tanpa crossfade, atau satu di kiri potongan, di kanannya, atau di tengahnya |
| `Milik FL (tanpa fade)` | Mematikan setiap sakelar dan mengembalikan panjang dan bentuknya |
| `Crossfade comp` | Panjang crossfade yang dipakai saat comping take, dalam milidetik |
| `Mainkan not terpotong di clip` | Not yang mulai sebelum clip pattern dimainkan dari awal clip |
| `Declick cepat untuk grup potong` | Ramp lebih cepat saat cut group memotong not |
| `Hukum panning` | Circular (tengah di 0 dB, +3 dB di sisi tujuan panning) atau Triangular (sisi yang lebih keras mempertahankan levelnya). Untuk insert Mixer dan channel Sampler |

## Customize

Jendela `Sesuaikan` bukan halaman Settings. Klik kanan toolbar dan pilih `Sesuaikan toolbar...`, atau klik kanan header track Playlist dan pilih `Elemen header track...`.

| Tab | Fungsinya |
|---|---|
| `Toolbar` | Panel toolbar mana yang tampil, urutan dan lebarnya, serta preset toolbar milik Anda sendiri |
| `Aksi tersemat` | Perintah yang Anda sematkan ke toolbar dari command palette |
| `Header track` | Kontrol yang ditampilkan header track Playlist yang tertaut, dan volume sebagai fader atau knob |
| `Menu` | Pilih menu utama atau menu klik kanan, lalu sembunyikan, pindahkan, atau warnai item-itemnya dan tambahkan pemisah. `Reset menu ini` dan `Reset semua menu` mengembalikannya. Item yang disembunyikan tetap berfungsi dari command palette dan pintasannya |

## Info

`Opsi › Info proyek...`. Judul, pembuat, genre, tautan web, dan komentar proyek, serta `Tampilkan halaman ini saat proyek dibuka`. Bagian bawah menampilkan kapan proyek dibuat dan lama pengerjaannya.

## Tempat LYNX menyimpan cache

LYNX SHARE menyimpan sebagian pekerjaan di disk supaya pemutaran atau pembukaan berikutnya lebih cepat. File-file ini boleh dihapus kapan saja. Mereka dibuat lagi saat dibutuhkan, dan tidak ada proyek yang bergantung padanya, kecuali satu kasus yang dicatat di bawah.

| Apa | Di mana | Ukuran |
|---|---|---|
| Salinan sample yang di-stretch (dibuat saat Anda mengubah tempo atau pitch) | Folder bernama `LYNX-cache` di folder sementara sistem | Dipangkas menjadi 3/4 dari 1 GB saat melebihi 1 GB, yang terlama dulu |
| Salinan hasil decode dari sample selain WAV, untuk pemutaran cepat | Folder `LYNX-cache` yang sama | Dipangkas menjadi 3/4 dari 2 GB saat melebihi 2 GB, yang terlama dulu |
| Gambar waveform (`wavecache`) | Folder cache LYNX SHARE (di bawah) | Paling banyak 600 file; yang terlama dihapus dulu |
| Gambar plugin untuk daftar plugin (`plugin-thumbs`) | Folder cache LYNX SHARE | Kecil |
| Suara yang diambil dari video, M4A / AAC yang didecode ke WAV, dan bip ADR (`video-audio`, `adr`) | Folder cache LYNX SHARE | Tanpa batas |

Folder cache LYNX SHARE adalah `~/.cache/LYNX` di Linux (atau di bawah `$XDG_CACHE_HOME`), `~/Library/Caches/LYNX` di macOS, dan folder pengaturan `LYNX` di Windows (`%APPDATA%\LYNX`).

Pemangkasan berjalan sekali per sesi, di latar belakang. File sementara sisa di cache stretch yang lebih tua dari satu jam juga dihapus.

Hati-hati dengan satu kasus: saat Anda mengirim suara sebuah video ke Playlist, proyek menunjuk ke WAV hasil ekstraksi di `video-audio`. Jangan kosongkan folder itu selama proyek memakainya. `File › Kumpulkan semua dan simpan` menyalin file seperti itu ke dalam proyek.

## Membersihkan proyek

Perintah-perintah ini menghapus file milik sebuah proyek, dan mereka bertanya dulu:

| Perintah | Fungsinya |
|---|---|
| `File › Hapus rekaman tak terpakai dan simpan...` | Menghapus take proyek ini di folder `Audio/Recorded`-nya yang tidak dipakai channel atau clip mana pun, lalu menyimpan. File dikirim ke tempat sampah jika sistem memiliki. Simpan proyek dulu. Saat Anda menutup proyek yang memiliki take yang tidak akan dipakai, LYNX SHARE menanyakan hal yang sama |
| `Alat › Makro › Bersihkan clip audio yang tidak dipakai` | Menghapus audio clip yang tidak ditempatkan di track Playlist mana pun |
| `File › Kumpulkan semua dan simpan` | Menyalin file dari luar folder proyek ke dalamnya, dan menyimpan |

Cadangan dan autosave ada di folder `autosave` di folder pengaturan. LYNX SHARE merotasinya sendiri.

Jika penyimpanan terputus, file tersembunyi bernama seperti `.<project>_temp<letters>.lynx` bisa tertinggal di samping proyek. Itu salinan parsial. Jika proyeknya sendiri terbuka dengan baik, Anda boleh menghapusnya.

## Perlu diketahui

- Timebase dikunci pada 960 tick per not seperempat. Proyek dari FL Studio dikonversi ke sana.
- Perubahan birama sepanjang lagu tidak ada di halaman Project. Tambahkan marker birama di penggaris Playlist.
- `Jalankan plugin di proses terpisah` berlaku untuk plugin yang dibuka setelahnya. Buka ulang proyek untuk memindahkan yang lain.
- Pengaturan pembaruan tidak ada di versi Microsoft Store, karena Store yang memperbaruinya.
- Pintasan ada di `Opsi › Kelola pintasan...`, bukan di halaman Settings.
- Beberapa sakelar ada di menu, bukan di jendela ini. `Latensi rendah saat merekam` ada di menu opsi rekaman di samping tombol rekam dan di menu `Perekaman ke disk` Mixer. `Gaya keyboard` ada di menu View Piano roll.
- Plugin database adalah sebuah folder, `Database plugin` di folder `LYNX` pada dokumen Anda. Anda bisa menatanya di file manager.

## Terkait

- [Pengaturan audio](/wiki/audio-setup/)
- [Kontroler MIDI](/wiki/midi-controllers/)
- [Pintasan](/wiki/shortcuts/)
- [Plugin](/wiki/plugins/)
- [Layout](/wiki/layouts/)
