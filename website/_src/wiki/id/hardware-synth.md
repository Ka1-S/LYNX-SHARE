---
source: 0bccef2fdb
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Channel `MIDI Out` tidak menghasilkan suara sendiri. Ia mengirim MIDI ke keyboard, modul synth, atau drum machine yang kamu colokkan ke komputer. LYNX SHARE mengirim not pada saat kamu akan mendengarnya, jadi hardware tetap sejalan dengan bagian lagu lainnya.

## Mengatur

1. Hubungkan synth. Buka `Opsi › Pengaturan MIDI...` (`F10`). Di bawah `Perangkat output`, perangkatmu seharusnya tercantum. Jika tidak, klik `Segarkan daftar perangkat`. Halaman ini menampilkan `Tidak ada perangkat output MIDI yang ditemukan.` saat tidak ada yang tercolok.
2. Beri perangkat itu nomor `Port`, misalnya 1. Nomor ini hanya nama yang menghubungkan channel dengan perangkat.
3. Di [Channel rack](/wiki/channel-rack/), klik kotak `+ tambah channel` dan tambahkan `MIDI Out`. Ada di menu instrumen di bawah `MIDI`.
4. Buka channel itu. Atur `Port`-nya ke nomor yang sama, dan pilih channel MIDI yang didengarkan synth-mu (1 sampai 16).
5. Tulis not untuk channel itu di [Piano roll](/wiki/piano-roll/), atau mainkan langsung. Synth akan memainkannya.

Satu port bisa punya beberapa perangkat, dan satu perangkat bisa dimainkan oleh beberapa channel. Plugin yang port input MIDI-nya bernomor sama juga memainkan channel itu.

## Yang dikirim channel

Jendela menampilkan 72 kontrol dalam 8 halaman, 9 knob per halaman.

| Item | Fungsinya |
|---|---|
| Not | Note on dan note off. `Petakan warna not ke channel MIDI` mengirim tiap not pada channel sesuai warnanya |
| Patch dan `Bank MSB / LSB` | Program change, dengan bank select opsional di depannya |
| Kontrol | Tiap knob mengirim sebuah controller (CC), RPN, NRPN, channel aftertouch, atau not. Klik kanan sebuah knob dan pilih `Atur...` untuk mengatur `Jenis`, `Kontroler`, `Rentang`, dan `Ganti channel` |
| `Kirim pan, volume, dan pitch` | Pan, volume, dan pitch milik channel itu dikirim sebagai CC 10, CC 7, dan pitch bend |
| `Reset` | Mengirim all controllers off (CC 121) dan sisa reset lainnya |
| `Kirim semua nilai kontrol sekarang` | Ada di menu `Opsi`. Mengirim ulang nilai setiap kontrol yang aktif |

Knob bergerak lewat automation clip dan event pattern, seperti knob lainnya. `Preset` memuat dan menyimpan satu set kontrol sebagai preset `.fst` FL Studio. Preset milikmu ada di bawah `Preset saya`.

## Pewaktuan

LYNX SHARE menghitung kapan kamu akan mendengar tiap not: awal blok, ditambah buffer, ditambah latensi output perangkat audio, ditambah delay plugin sebelumnya. Pesan dikirim pada saat itu. Jika suara synth-mu juga diputar lewat perangkat audio, keduanya tetap bersama.

Not yang masih ditahan saat kamu menghentikan pemutaran diakhiri, jadi tidak ada yang menggantung.

## Yang belum bisa

- Pesan SysEx tidak dikirim ke port hardware.
- Di Linux, pesan bisa keluar terlambat beberapa milidetik. Hasilnya lebih andal dengan prioritas real-time yang diatur, seperti di [Pengaturan audio](/wiki/audio-setup/).
- Belum ada instrumen gabungan yang mengirim MIDI ke synth dan membawa kembali audionya dengan kompensasi delay. Colokkan audio synth ke sebuah input dan pakai di insert Mixer, atau pakai [Hardware Insert](/wiki/hardware-outputs/).
- Jalurnya diuji tanpa port sungguhan, dengan pengganti. Laporkan jika gagal dengan perangkatmu.

Untuk menyinkronkan clock synth juga, lihat [Sinkronisasi dengan hardware](/wiki/sync-with-hardware/).

## Terkait

- [Sinkronisasi dengan hardware](/wiki/sync-with-hardware/)
- [Kontroler MIDI](/wiki/midi-controllers/)
- [Channel rack](/wiki/channel-rack/)
- [Kirim ke perangkat outboard](/wiki/hardware-outputs/)
