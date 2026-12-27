---
source: b10a71b4f9
review: machine-translated, native review due in 0.1.36 (round 193a)
---
Keyboard MIDI atau kontroler pad apa pun bisa dipakai dengan LYNX SHARE. Sebagian mengatur dirinya sendiri. Yang lain perlu beberapa klik per knob atau tombol.

## 1. Aktifkan

1. Colokkan kontroler dan buka `Opsi › Pengaturan MIDI...` (`F10`).
2. Centang di bawah `Perangkat input`. Kalau tidak ada di daftar, klik `Segarkan daftar perangkat`.
3. Mainkan satu tuts. Channel yang terpilih di [Channel rack](/wiki/channel-rack/) berbunyi.

Sebuah kontroler sering menampilkan dua port atau lebih. Yang pertama biasanya membawa tuts dan pad. Yang kedua, sering dengan `DAW`, `MCU`, atau `MIDIIN2` di namanya, membawa tombol transport, fader, dan lampu. Centang keduanya.

## 2. Lihat apakah ia mengatur dirinya sendiri

Lihat `Jenis kontroler` di samping setiap port.

- Nama profil dalam tanda kurung: tombol, fader, knob, pad, dan lampu sudah diatur. Lanjut ke langkah 5.
- `Pengontrol generik`: kontroler Anda memainkan not. Tautkan kontrol lainnya seperti di langkah 3 dan 4.

Yang berikut punya profil. Kebanyakan bekerja lewat port kedua, dan sebagian perlu pengaturan di perangkatnya.

| Kontroler | Yang dilakukan dulu |
|---|---|
| Arturia MiniLab 3 | Aktifkan port `MiniLab 3 MCU` |
| Arturia KeyLab Essential mk3 | Di MIDI Control Center milik Arturia, atur mode DAW ke Mackie Control dan aktifkan port `MCU/HUI` |
| Novation Launchkey MK3 | Centang port keduanya (`DAW`) |
| Akai APC Key 25 mk2 | Centang port keduanya |
| Akai Fire | Tidak ada. Kalau tidak dikenali dari namanya, pilih `Akai Fire` sendiri |
| Korg nanoKONTROL2 | Nyalakan dalam mode Mackie Control, lalu pilih jenisnya sendiri |
| Kontroler lain dengan mode Mackie Control | Pindahkan ke mode itu. Kalau tidak dikenali dari namanya, pilih `Mackie Control Universal` sendiri |

Profil-profil ini ditulis dari dokumen pembuatnya. Profil ini belum dicoba di perangkat sungguhan, jadi [beri tahu kami](https://github.com/Ka1-S/LYNX-SHARE/issues) bagaimana punya Anda bekerja.

Akai MPK mini belum punya profil. Tautkan seperti di langkah 3 dan 4.

## 3. Menautkan knob atau fader

1. Klik kanan knob atau fader di LYNX SHARE.
2. Pilih `Tautan cepat: gerakkan knob pada kontroler (LYNX)`.
3. Gerakkan knob atau fader di kontroler Anda. Kontrol itu tertaut, dan tautannya disimpan bersama proyek.

Untuk knob sebuah instrumen, buka instrumennya dan lakukan hal yang sama pada setiap knob.

## 4. Menautkan play, stop, record, dan clip

1. Pilih `Opsi › Mode pemetaan MIDI`. Dalam [Clip-launch layout](/wiki/layouts/), tekan `Ctrl+M`.
2. Semua yang bisa dipetakan diberi warna. Klik play, stop, atau record. Dalam Clip-launch layout Anda juga bisa mengeklik clip, scene, atau `Rekaman Sesi`.
3. Tekan tombol atau pad di kontroler Anda.
4. Matikan `Mode pemetaan MIDI` dengan cara yang sama. Sekarang pemetaannya bekerja.

Kalau tombol transport keyboard Anda bisa mengirim MMC (MIDI Machine Control), pilih itu di keyboard, dengan nomor perangkat 127 (semua) atau 0. Play, stop, dan record lalu bekerja tanpa menautkan apa pun, dan mundur serta maju bergerak satu bar. Satu tekanan yang datang sebagai MMC sekaligus sebagai not terpetakan dihitung sekali. Sakelarnya adalah `Putar, stop, dan rekam dari tombol MMC (LYNX)` di pengaturan MIDI, aktif secara default.

## 5. Memainkan clip dari pad

Pilih `Tampilan › Tata letak › Peluncuran clip (Ableton Live)` untuk melihat grid clip. Dengan Akai APC Key 25 mk2, Akai Fire, atau Novation Launchkey MK3, pad menampilkan sebagian dari grid itu. Dengan kontroler lain, petakan pad yang Anda mau seperti di langkah 4.

| | Akai APC Key 25 mk2 | Novation Launchkey MK3 |
|---|---|---|
| Mengubah pad dari step ke clip | Shift + Play | Device Lock |
| Memainkan clip, atau merekam ke slot kosong pada track yang siap rekam | Pad-nya | Pad-nya |
| Memainkan scene | Scene Launch, satu tombol per baris | Tombol `>` memainkan baris atas |
| Berhenti | Sebuah tombol track, atau Stop All Clips | Stop / Solo / Mute menghentikan semua clip |
| Pindah ke track dan scene lain | Shift + tombol track 1 sampai 4 | Tombol track dan scene |

Pad yang menyala berisi clip. Pad menjadi hijau saat clip bermain, berkedip saat clip menunggu giliran, dan merah saat merekam.

## 6. Memakai Akai Fire

Empat tombol mode menentukan apa yang dilakukan ke-64 pad.

| Mode | Pad |
|---|---|
| STEP | Satu baris adalah satu channel, satu pad adalah satu step. Tekan untuk memasang, tekan lagi untuk menghapus |
| NOTE | Memainkan channel yang dipilih, seperti tuts piano atau dengan jarak kuart per baris. Untuk menggantinya, tekan SELECT lalu putar |
| DRUM | Memainkan pad FPC, potongan slicer atau, setelah SELECT, satu pad per channel |
| PERFORM | Memainkan clip di layar: kisi clip di tata letak peluncuran clip, atau Playlist dalam mode performance |

- Putar SELECT untuk berpindah baris. Tombol GRID berpindah step, oktaf, atau clip.
- Tahan pad sebuah step dan putar knob untuk mengubah step itu: velocity, panning, Mod X, atau Mod Y. SELECT tetap memindahkan baris selama Anda menahan pad.
- Tombol di samping knob menentukan apa yang dikendalikan: channel, track mixer, atau instrumen. User 1 adalah kontrol 1 sampai 4 milik instrumen, User 2 kontrol 5 sampai 8. Knob yang Anda tautkan sendiri mengikuti tautan Anda di keempatnya.
- Kalau tidak ada clip di layar, pad PERFORM tetap gelap.

Akai tidak menerbitkan peta MIDI untuk Fire, jadi profilnya mengikuti [penjelasan SEGGER](https://blog.segger.com/decoding-the-akai-fire-part-1/). Profil ini juga belum dicoba di perangkat sungguhan. Layar kecilnya belum dipakai untuk saat ini.

## Kalau tidak terjadi apa-apa

- Di Windows banyak kontroler hanya bisa dipakai satu program pada satu waktu. Tutup program musik lain dan aplikasi pembuatnya, lalu klik `Segarkan daftar perangkat`.
- Lampu tetap mati: baca baris di samping `Jenis kontroler`. Baris itu menyebut port tujuan lampu dikirim.
- Knob atau fader dari sebuah profil awalnya tidak melakukan apa-apa: ia mengambil alih begitu mencapai nilai di layar, supaya tidak ada yang melompat. Yang Anda tautkan sendiri langsung mengubah nilainya. Aktifkan `Pickup (mode takeover)` di pengaturan MIDI supaya ia juga menunggu.

Ada yang salah dengan punya Anda? Tolong [beri tahu kami](https://github.com/Ka1-S/LYNX-SHARE/issues).

## Terkait

- [Controller MIDI](/wiki/midi-controllers/)
- [Tata letak](/wiki/layouts/)
- [Merekam](/wiki/recording/)
- [Mainkan synth hardware](/wiki/hardware-synth/)
