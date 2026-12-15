---
source: 47827f9132
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
MPE (MIDI Polyphonic Expression) membuat setiap not punya bend, slide, dan tekanannya sendiri, seperti cara memainkan Seaboard, Linnstrument, atau Push 3. Ini tambahan LYNX SHARE: FL Studio tidak punya saklar MPE. LYNX SHARE memetakan MPE ke properti not yang sudah dimiliki Piano roll.

## Jadi apa setiap gestur

| Di kontroler | Pesan MIDI | Properti not | Di mana kamu melihatnya |
|---|---|---|---|
| Menggeser jari ke samping atau membengkokkan tuts | Pitch bend pada channel milik not itu sendiri | `Pitch halus`, dalam cent | Kotak lane Piano roll: `Pitch halus` |
| Menggeser jari ke atas dan bawah (slide, timbre) | CC 74 | `Mod X` | Kotak lane: `Mod X` |
| Menekan lebih keras setelah sentuhan | Channel pressure | `Mod Y` | Kotak lane: `Mod Y` |

Skalanya:

- Pitch bend: rentang bend channel anggota adalah 48 semiton, bawaan spesifikasi MPE. Fine pitch menampung -120 sampai +120 cent, jadi bend yang lebar dipotong di 1,2 semiton.
- CC 74: titik tengah (64) adalah `Mod X` 0,5, pusatnya. Nilai yang lebih rendah turun menuju 0, yang lebih tinggi naik menuju 1.
- Pressure: tanpa tekanan adalah `Mod Y` 0,5, tekanan penuh adalah 1. `Mod Y` di bawah 0,5 tidak mengirim tekanan.

## Menyalakannya

1. Buka `Opsi › Pengaturan MIDI...` (`F10`).
2. Cari perangkatnya. Di daftar pertama, yang berbunyi `Channel MIDI mana pun`, pilih `Pengontrol MPE` (di akhir daftar).
3. Di kotak di sampingnya pilih channel anggota, dari `Channel 2` sampai `Channels 2-16`. Zona bawah MPE memakai channel MIDI 1 sebagai channel master dan channel dari 2 ke atas masing-masing untuk satu not.
4. Mainkan. Pilih sebuah channel di [Channel rack](/wiki/channel-rack/) dengan instrumen yang mengikuti nilai-nilai itu.

Sampler dan synth bawaan LYNX SHARE mengikuti fine pitch, `Mod X`, dan `Mod Y`. Plugin pihak ketiga mendapat MPE saat `MPE` menyala di bawah `MIDI` pada `Pengaturan wrapper` jendela plugin. Tiap not lalu keluar di channel MIDI-nya sendiri, dari 2 sampai 16, dengan fine pitch sebagai pitch bend channel itu, `Mod X` sebagai CC 74, dan `Mod Y` sebagai pressure. Plugin yang membaca tuning per-not VST3 mendapat pitch dengan cara itu.

## Merekam dan mengedit

Not yang direkam menyimpan satu nilai dari ketiganya per not. Mereka tampil sebagai not biasa di [Piano roll](/wiki/piano-roll/), dan kotak lane mengeditnya.

Di tampilan clip Clip-launch layout, tab `MPE` menampilkan kurva tiap not. Set Live dengan ekspresi per-not terbuka beserta kurvanya. Tab ini punya lane untuk `Slide`, `Tekanan`, `Velocity`, dan `Release velocity`, dipilih dari menu `Tampilkan lajur:`. Di sebuah lane, klik garisnya untuk menambah titik, seret titik untuk memindahkannya, dan klik dua kali untuk menghapusnya. `B` adalah Draw Mode: seret untuk menggambar kurva. Kurvanya mencakup pitch bend, slide, dan pressure.

## Batasan

- Hanya zona bawah yang didukung.
- MPE hanya masuk ke fine pitch, `Mod X`, dan `Mod Y`. Ini bukan routing modulasi per-voice yang umum.
- Belum dibandingkan dengan referensi rekaman dari program lain, dan belum dicoba dengan kontroler MPE sungguhan dalam pengujian LYNX SHARE sendiri.

## Terkait

- [Controller MIDI](/wiki/midi-controllers/)
- [Piano roll](/wiki/piano-roll/)
- [Tata letak](/wiki/layouts/)
