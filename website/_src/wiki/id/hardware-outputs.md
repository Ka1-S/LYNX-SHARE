---
source: 5fd4d910c0
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Dua alat membawa suara keluar dari LYNX SHARE ke hardware sungguhan. `Target output audio` mengirim sebuah insert ke output audio interface-mu. `Insert hardware` adalah efek yang mengirim suara keluar, menerimanya kembali, dan menyelaraskannya dengan sisa mix.

Keduanya memerlukan perangkat audio dengan lebih dari satu output atau input. Pilih dulu di [Pengaturan audio](/wiki/audio-setup/).

## Mengirim insert ke sebuah output

1. Buka [Mixer](/wiki/mixer/) dan pilih sebuah insert.
2. Di panel efek, klik kotak output di bagian bawah. Menunya berjudul `Target output audio`.
3. Buka `Kirim ke output hardware (opsional)`. Di Master namanya `Output hardware`.
4. Pilih sebuah `Pasangan stereo`, atau satu output di bawah `Mono (satu output)`.

Insert tetap diputar lewat Master. Output hardware adalah salinan tambahan dari sinyalnya setelah fader. Salinan itu ditunda supaya tetap sejalan dengan Master.

Untuk satu output, setiap channel punya menu kecil:

| Pilihan | Yang keluar |
|---|---|
| `Jumlah L + R (mono)` | Kiri dan kanan dicampur. Suara yang di tengah mempertahankan levelnya |
| `Sisi kiri saja` | Sisi kiri |
| `Sisi kanan saja` | Sisi kanan |

`Kembali ke Master saja` menghapus output tambahan. Di Master, `Kembali ke output bawaan` kembali ke pasangan pertama, dan `(tidak ada)` mematikan output Master sendiri. Pilihan yang tidak dimiliki perangkat ditampilkan sebagai `(hilang)`. Catatan di bawah daftar mengingatkanmu kalau perangkatmu hanya punya 2 output.

Pakai ini untuk mix headphone, monitor controller, dan rig live. `File › Ekspor` juga bisa menulis semuanya ke satu file: di jendela ekspor atur `Channel` ke `Output perangkat keras, satu channel masing-masing (LYNX)`.

## Menjalankan track lewat gear outboard

`Insert hardware` adalah ekstra LYNX SHARE. Tambahkan ke slot efek seperti efek lain.

| Kontrol | Fungsinya |
|---|---|
| `Kirim`, `Return` | Level keluar dan level kembali, 24 dB ke kedua arah |
| `Dry/wet` | `Dry/wet` pada nilai bawaannya hanya mengirim return. Turunkan untuk mencampur sinyal asli |
| `Inversi` | Membalik fase return |
| `Output`, `Output mono` | Output perangkat tempat gear-mu dicolok, sebagai pasangan atau mono |
| `Input`, `Input stereo` | Input perangkat tempat return kembali, sebagai pasangan atau satu channel |
| `Ping` | Mengukur round trip |

Lakukan ini sekali untuk setiap setup:

1. Sambungkan kabel dari output ke gear-mu dan dari gear kembali ke sebuah input.
2. Pilih `Output` dan `Input`. Sebelum itu, editor berkata `Pilih output dan input yang tersambung ke perangkat Anda`.
3. Klik `Ping`. LYNX SHARE mengirim beberapa klik keluar dan mendengarkannya di return. Jendela menampilkan round trip dalam sample dan milidetik, lalu `Terukur: delay dikompensasi`.

Round trip dilaporkan sebagai delay plugin, sehingga track lain ditunda sebesar yang sama dan semuanya tetap sejalan. Kalau ping gagal, jendela menjelaskan sebabnya: tidak ada klik yang kembali (periksa kabel dan level return), ada klik yang hilang, atau round trip tidak stabil.

Kalau kamu mengganti perangkat audio atau ukuran buffer, waktu yang terukur tidak cocok lagi. LYNX SHARE bertanya `Ping sekarang` atau `Nanti` saat menyadarinya, dan insert berkata `Diukur untuk pengaturan audio lain`.

## Ekspor

Gear tidak bisa berjalan lebih cepat dari lagu, jadi ekspor biasa melewatkan sinyal kering lewat Hardware Insert, tetap ditunda agar sejajar. Untuk menyimpan return di dalam file, centang `Render melalui hardware secara real-time` di jendela ekspor. Ekspor lalu memakan waktu sepanjang lagu dan transport tidak boleh disentuh. Lihat [Ekspor](/wiki/exporting/).

## Terkait

- [Mixer](/wiki/mixer/)
- [Pengaturan audio](/wiki/audio-setup/)
- [Merekam](/wiki/recording/)
