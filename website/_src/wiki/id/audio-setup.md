---
source: 6da1c6e236
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![Halaman Audio di jendela Settings, belum ada perangkat output yang dipilih](/assets/img/wiki/settings-audio.webp)

Halaman Audio di jendela Settings menentukan ke mana suara keluar dan dari mana rekaman masuk. Buka lewat `Opsi › Pengaturan audio...`. Wizard penyiapan (`Opsi › Wizard penyiapan (bahasa, audio, folder plugin)...`) juga menguji output audio.

## Mengeluarkan suara

1. Buka `Opsi › Pengaturan audio...`.
2. Pilih `Driver`. Catatan di bawah kotaknya menjelaskan untuk apa driver itu cocok.
3. Pilih `Perangkat output`.
4. Klik `Putar suara uji`.
5. Baca bagian `Status`. Di situ tampil driver yang berjalan, sample rate, dan latensi output, atau `Tidak ada perangkat audio yang terbuka: pilih perangkat output.`

## Driver

Kotak `Driver` mencantumkan jenis driver di sistem Anda.

| Sistem | Driver | Fungsinya |
|---|---|---|
| Windows | Windows Audio (shared) | Program lain tetap bersuara. Windows mencampur semua program dalam langkah tetap, jadi buffer tidak bisa lebih kecil dari langkah itu |
| Windows | Windows Audio (shared, low-latency period) | Tetap bersama, tetapi meminta Windows memakai periode pencampuran yang lebih pendek. Hanya sebagian driver yang mendukungnya |
| Windows | Windows Audio (exclusive, lowest latency) | LYNX SHARE memakai perangkat sendirian. Program lain jadi senyap selama LYNX SHARE memutar |
| Windows | DirectSound (legacy) | Jalur audio Windows lama dengan latensi tinggi. Dipakai kalau yang lain gagal |
| Windows | ASIO | Driver latensi rendah. Driver ASIO dari pabrikan bekerja dengan perangkatnya sendiri |
| Windows | LYNX ASIO (built in) | Driver ASIO milik LYNX SHARE, untuk perangkat apa pun, pemutaran dan perekaman. `Pengaturan driver...` memilih mode bersama atau eksklusif dan perangkatnya |
| macOS | Core Audio | Audio bawaan sistem, dipakai bersama program lain |
| Linux | PipeWire (native) | LYNX SHARE berbicara langsung dengan PipeWire. `System default` mengikuti output yang dipilih di pengaturan suara sistem |
| Linux | JACK / PipeWire | Untuk server JACK yang sedang berjalan, atau PipeWire dengan `pipewire-jack` |
| Linux | ALSA | Berbicara langsung dengan kartu suara. `default` atau `pipewire` berbagi perangkat, sedangkan perangkat `hw:` mengambil kartunya untuk LYNX SHARE sendiri |

Di Linux, saat pertama kali dijalankan, LYNX SHARE membuka yang pertama dari PipeWire, JACK dan ALSA yang memiliki perangkat. Pilihan yang tersimpan dipertahankan.

`JACK / PipeWire` memerlukan server JACK yang sedang berjalan (jackd atau jackdbus), atau PipeWire dengan `pipewire-jack`. Pilih `ALSA` dan perangkat `hw:` untuk latensi terendah langsung ke kartu suara. Panduan Linux, [docs/LINUX.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/docs/LINUX.md), memiliki rinciannya: penyiapan prioritas real-time, catatan Flatpak (tidak ada klien JACK mandiri) dan bagaimana LYNX SHARE tampil di alat PipeWire.

## Pengaturan di halaman ini

| Pengaturan | Fungsinya |
|---|---|
| `Driver` | Jenis driver, dari tabel di atas |
| `Perangkat output` | Tempat Master diputar |
| `Perangkat input` | Sumber untuk rekaman audio dan untuk input insert Mixer. Bawaannya `(tidak ada)` |
| `Sample rate` | Rate yang ditawarkan perangkat |
| `Ukuran buffer` | Ukuran yang ditawarkan perangkat, masing-masing dengan latensinya dalam milidetik. Buffer kecil merespons lebih cepat saat Anda bermain. Buffer besar memberi CPU lebih banyak ruang, dengan lebih sedikit bunyi klik |
| `Pengaturan driver...` | Membuka jendela milik driver itu sendiri (driver ASIO) |
| `Putar suara uji` | Memutar suara uji lewat perangkat output |
| `Rekam audio input` | Merekam dua channel input pertama ke insert baru kalau tidak ada insert yang disiagakan |
| `Format file` | Rekaman berupa WAV 24-bit atau WAV 32-bit float, dengan sample rate perangkat |
| `Ukur round trip` | Memutar 8 klik dari `Output ping` ke `Input ping` lewat kabel atau loopback, lalu mengukur jedanya supaya take jatuh di tempat Anda memainkannya. Jika klik kembali terlalu pelan (misalnya dari output headphone yang volumenya hampir habis), noise pelan diputar selama 3 detik dan jedanya dihitung dari noise itu |
| `Ukur ulang setiap kali perangkat dibuka` | Untuk loopback yang tetap terpasang: round trip bisa sedikit berubah setiap kali driver mulai, jadi pengukuran dijalankan lagi satu detik setelah perangkat terbuka. Mati secara bawaan, karena klik diputar di output ping |
| `Penyesuaian halus (sample)` | Menggeser setiap take baru. Nilai positif berarti lebih awal di Playlist |
| `Track metronom` | Track Mixer tempat metronom diputar. `---` berarti Master. Klik tidak pernah ikut dalam ekspor |
| `Putar not terpotong saat transport` | Memainkan not yang melewati posisi awal |
| `Reset plugin saat transport` | Menghapus ekor efek saat pemutaran dimulai atau melompat |

## Render ahead

`Render lebih dulu (CPU lebih ringan pada buffer kecil)` menyala secara bawaan. Ada di bagian `CPU` pada halaman Audio, bersama `Smart disable` dan opsi multithread. Ini ekstra LYNX SHARE, bukan pengaturan FL Studio.

Buffer kecil bagus untuk bermain, tetapi memberi komputer waktu yang sangat sedikit untuk tiap potongan suara. Proyek yang berat lalu bisa berderak, padahal beban rata-ratanya rendah. Render ahead memberi bagian-bagian yang lambat lebih banyak ruang.

Saat menyala, bagian proyek yang tidak dimainkan langsung oleh siapa pun dirender sedikit lebih awal, di thread lain, dan ditaruh dalam antrean tunggu. Audio callback, kode yang dipanggil perangkat suara, lalu hanya perlu memainkan bagian live dan mencampur apa yang sudah siap. Suaranya sama persis bit demi bit seperti tanpa fitur ini. Yang berubah hanya kapan pekerjaannya dilakukan.

Beberapa hal selalu tetap real-time, jadi Anda mendengarnya seketika:

- insert dengan input audio, output hardware atau insert hardware, dan insert yang sedang merekam
- channel yang sedang Anda mainkan: channel terpilih, not dari keyboard MIDI, apa pun yang baru Anda mainkan
- Master dan semua yang diberi makan oleh bagian live, seperti send
- metronom dan jendela plugin yang menampilkan meter live

Untuk sisanya, perubahan yang dibuat saat memutar terdengar sedikit terlambat: gerakan knob, gerakan fader, not yang Anda edit di pattern, atau jendela milik plugin itu sendiri. Paling lama sekitar 25 ms. Selama Anda terus memutar knob, jedanya menyusut menjadi sekitar satu buffer, dan kembali membesar seperempat detik setelah Anda berhenti.

Berhenti atau melompat-lompat di dalam lagu membuang apa yang sudah dirender lebih awal. Ekspor offline tidak pernah memakai render ahead.

Matikan jika Anda butuh suatu edit terdengar pada saat yang sama di buffer besar, atau jika ingin menguji sesuatu terhadap jalur real-time biasa. Kalau proyek Anda sudah berjalan baik pada ukuran buffer Anda, Anda tidak akan melihat perbedaan.

Belum ada tanda di layar yang menunjukkan kapan render ahead bekerja.

## Kalau tidak ada suara

- Lihat `Status` dulu. Kalau tidak ada perangkat yang terbuka, pilih perangkat output.
- Coba driver lain. Di Windows, `Windows Audio (bersama)` membuat program lain tetap bersuara, dan `DirectSound (lama)` ada untuk saat yang lain gagal.
- Periksa fader Master di [Mixer](/wiki/mixer/) dan knob `MASTER` di toolbar.
- Dalam mode Pattern hanya pattern saat ini yang diputar. Kalau kosong, Anda tidak mendengar apa-apa. Tekan `L` untuk mode Song.
- Di Linux, kalau suara putus-putus, `Status` menunjukkan apakah thread audio mendapat prioritas real-time. Solusinya ada di [Pemecahan masalah](/wiki/troubleshooting/).

## Kalau perangkat audio berhenti

Audio interface bisa menghilang di tengah sesi: kabel USB tercabut, driver restart, atau sistem melepas perangkatnya. LYNX SHARE memantau hal ini dan tidak membiarkan Anda menebak-nebak.

Yang terjadi:

1. LYNX SHARE menampilkan pemberitahuan, `The audio device {name} stopped`, dengan nama perangkatnya.
2. Kalau Anda sedang merekam, perekaman berhenti dan take-nya disimpan. Pemberitahuan menyebutkannya: `Recording stopped and the take is kept.` Apa yang sempat masuk ke file sebelum perangkat hilang ada di dalam take.
3. Sementara itu sistem mungkin beralih ke output bawaannya. LYNX SHARE tidak menganggap itu pilihan Anda.
4. Saat perangkat tercantum lagi, LYNX SHARE membukanya kembali dengan driver, sample rate, dan ukuran buffer yang tadi dipakai. Ia mencoba sekitar tiap 2 detik dan menyerah setelah sekitar 20 detik. Pemberitahuan kedua berbunyi `{name} is back: LYNX SHARE uses it again`.

Kalau Anda memilih perangkat lain sendiri di `Opsi › Pengaturan audio...` saat yang pertama hilang, pilihan itu tetap. LYNX SHARE tidak beralih kembali dengan sendirinya.

Kalau tidak terbuka kembali dengan sendirinya:

- Periksa apakah perangkat muncul di `Perangkat output`. Pilih lagi dan klik `Putar suara uji`.
- Coba kabelnya dan port USB lain, lalu `Segarkan daftar perangkat` di halaman MIDI untuk perangkat MIDI.
- Dengan driver yang perlu di-restart (misalnya setelah update), pilih perangkat itu lagi setelah me-restart driver atau komputernya.

Perangkat MIDI mengikuti gagasan yang sama. Keyboard yang Anda colok belakangan muncul di daftar `Perangkat input` tanpa restart.

Kalau LYNX SHARE berakhir saat sedang membuka perangkat, misalnya karena driver hang, saat dijalankan berikutnya hal itu dicatat setelah pesan tentang akhir yang tak terduga: `It stopped while the audio device {name} was opening, so LYNX SHARE started with the default device this time.` Pilih perangkat itu lagi di `Opsi › Pengaturan audio...` kalau driver-nya sudah berfungsi. [Pemecahan masalah](/wiki/troubleshooting/) memiliki lebih banyak.

## Baik diketahui

- ASIO hanya ada di Windows.
- Dengan `Windows Audio (bersama)`, buffer terkecil adalah langkah pencampuran sistem. Catatan di bawah kotak `Driver` menyebut angkanya untuk perangkat Anda. Untuk latensi lebih rendah, pakai mode eksklusif atau driver ASIO.
- Dengan PipeWire, buffer berkisar dari 32 sampai 2048 sample dan sample rate dari 44,1 sampai 192 kHz. Kalau PipeWire mempertahankan rate-nya sendiri, ia me-resample stream LYNX SHARE.
- Dengan PipeWire, saat perangkat bernama dicabut, LYNX SHARE kembali ke `System default` dan mempertahankan ukuran buffer.
- Jika PipeWire membuka perangkat tetapi tidak pernah meminta audio dari LYNX SHARE, sebuah pesan memberitahukannya setelah satu setengah detik. Ini terjadi saat tidak ada session manager (WirePlumber) yang berjalan untuk menghubungkan stream. Jalankan, misalnya dengan `systemctl --user start wireplumber`, atau pilih ALSA.
- `Status` juga menampilkan beban CPU audio dan menghitung dropout (buffer underrun). Dengan input terbuka, ia menampilkan latensi input dan round trip: hasil ukur jika `Ukur round trip` sudah memiliki hasil untuk pengaturan ini, jika tidak angka dari driver.
- Driver sering melaporkan jeda yang lebih kecil daripada yang sebenarnya. ASIO4ALL dengan interface USB melewatkan sekitar 4 ms, dan `Windows Audio (bersama)` bisa melewatkan jauh lebih banyak. Tanpa pengukuran, take lalu jatuh terlambat sebanyak itu. Ukur round trip sekali untuk setiap driver, perangkat, sample rate, dan ukuran buffer dengan kabel atau loopback dari output ke input. Tanpa loopback tidak ada yang bisa mengukurnya, dan angka dari driver yang dipakai.
- ASIO4ALL menyimpan pilihan perangkatnya untuk setiap program. Jika LYNX SHARE tidak bersuara dengan ASIO4ALL, klik `Pengaturan driver...` lalu nyalakan interface Anda di sana.
- Di Mac, untuk merekam dari satu perangkat dan memutar lewat perangkat lain (misalnya mikrofon USB dan speaker bawaan), gabungkan keduanya di Audio MIDI Setup: "+" › "Create Aggregate Device", centang kedua perangkat dan nyalakan "Drift Correction" untuk perangkat yang bukan sumber clock. Lalu pilih perangkat agregat itu sebagai `Perangkat output` dan `Perangkat input`. Dua perangkat terpisah masing-masing memakai clock sendiri, dan pada rekaman panjang keduanya bergeser, yang bisa menimbulkan klik.
- Headphone dan speaker Bluetooth menambahkan jeda sendiri, sering 100 sampai 300 ms, yang tidak dilaporkan driver, dan banyak headset beralih ke mode kualitas rendah selama mikrofonnya terbuka. Rekam dan main live lewat headphone berkabel atau output interface Anda; Bluetooth cukup untuk mendengarkan hasilnya.
- Anda bisa menampilkan daftar driver dan perangkat tanpa membuka jendelanya. Lihat `--devices` di [Command line](/wiki/command-line/).

## Dari FL Studio: opsi buffer-nya

Pengaturan audio FL Studio memiliki empat sakelar buffer. LYNX SHARE tidak memiliki satu pun, dengan alasan berikut:

| FL Studio | Di LYNX SHARE |
|---|---|
| `Mix in buffer switch` (ASIO) | Selalu aktif: LYNX SHARE melakukan mix di dalam buffer switch driver |
| `Triple buffer` (ASIO) | Gunakan `Render lebih dulu (CPU lebih ringan pada buffer kecil)` (aktif secara bawaan) atau buffer yang lebih besar. Keduanya mencegah klik saat CPU hampir penuh |
| `Use hardware buffer` (Primary Sound Driver) | Windows tidak lagi melakukan mix DirectSound di hardware sejak Vista |
| `Use 32-bit buffer` (Primary Sound Driver) | `Windows Audio` dan ASIO sudah berjalan dalam 32-bit float. `DirectSound (lama)` tetap 16-bit |

## Terkait

- [Pengaturan](/wiki/settings/)
- [Merekam](/wiki/recording/)
- [Controller MIDI](/wiki/midi-controllers/)
- [Pemecahan masalah](/wiki/troubleshooting/)
- [Tips performa](/wiki/performance-tips/)
- [Kirim ke gear outboard](/wiki/hardware-outputs/)
