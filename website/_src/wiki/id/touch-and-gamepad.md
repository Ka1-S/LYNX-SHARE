---
source: 06619d7a27
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Dua fitur tambahan LYNX SHARE membuat aplikasi bisa dimainkan tanpa mouse dan keyboard. Keduanya mati sampai kamu menyalakannya, dan keduanya boleh diabaikan tanpa biaya apa pun.

## Layar sentuh

Mode Touch dibuat untuk laptop dan tablet berlayar sentuh. Mouse tetap berfungsi seperti biasa.

1. Saat LYNX SHARE melihat jari untuk pertama kalinya, ia menawarkan `Nyalakan mode sentuh`. Kamu juga bisa memakai `Tampilan › Mode sentuh` di layout Simple, atau sakelar di `Opsi › Ekstra LYNX...`.
2. Gunakan jarimu.

| Gestur | Fungsinya |
|---|---|
| Ketuk | Sebuah klik |
| Seret | Seretan mouse. Jari boleh bergeser sampai sekitar 10 piksel dan tetap dihitung sebagai ketukan |
| Tekan lama (sekitar setengah detik) | Klik kanan di tempat itu: menu dari apa yang ada di bawah jarimu. Berfungsi di setiap layout |
| Tekan lama pada knob | Membuka pop-up nilai dengan tombol `-` dan `+` |
| Dua jari bergerak bersama | Menggulir timeline dan editor |
| Cubit | Memperbesar atau memperkecil timeline dan editor |

Di [layout Simple](/wiki/simple-layout/), mode Touch juga membuat kontrol seukuran jari (sama dengan `Kontrol besar (ukuran sentuh)` di menu `Tampilan`). Gulir dua jari dan cubit hanya berfungsi di layout Simple. Di layout lain kamu mendapat ketuk, seret, dan tekan lama.

Untuk memainkan not dengan jari, lihat keyboard sentuh di [Kontroler MIDI](/wiki/midi-controllers/).

## Game controller

Game controller menjalankan transport dan bisa ditautkan ke kontrol apa pun. Ia berfungsi di Windows dan Linux dengan kontroler bergaya Xbox. Di macOS, mencentangnya menampilkan `Pengontrol game belum didukung di sistem ini. Gunakan kontroler MIDI saja.`

1. Colokkan kontrolernya.
2. Buka `Opsi › Pengaturan MIDI...` (`F10`) dan centang `Gunakan pengontrol game`.
3. LYNX SHARE menampilkan `Pengontrol game tersambung`. Ia menampilkan `Pengontrol game terputus` saat kamu mencabutnya.

### Peta bawaan

| Kontrol | Fungsinya |
|---|---|
| `A` | Putar / berhenti |
| `B` | Rekam |
| `X` | Undo |
| `Y` | Metronom |
| D-pad atas / bawah | Track sebelumnya / track berikutnya |
| D-pad kiri / kanan | Mundur satu bar / maju satu bar |
| `LB` / `RB` | Pattern sebelumnya / pattern berikutnya |
| `Awal` | Jendela ekspor |
| `Kembali` (tahan) | Menampilkan gambar seluruh peta |
| `LT` / `RT` | Volume track terpilih turun / naik selama ditahan, 12 dB per detik pada tekanan penuh |
| Stik kiri, kiri dan kanan | Pan track terpilih |
| Stik kanan | Bebas: tautkan ke knob apa pun |

### Menautkan tombol atau stik ke sebuah kontrol

Setiap tombol dan stik juga mengirim controller MIDI pada channel 16. Tombol mengirim 127 saat ditekan dan 0 saat dilepas. Stik dan trigger mengirim 0 sampai 127, dengan stik berpusat di 64.

1. Klik kanan sebuah knob dan pilih `Tautan cepat: gerakkan knob pada kontroler (LYNX)`.
2. Gerakkan stik atau tekan tombol di kontroler.

Tautannya bekerja seperti [tautan kontroler MIDI](/wiki/midi-controllers/) lainnya. Controller yang dipakai adalah 102 sampai 115 untuk 14 tombol, 20 dan 21 untuk trigger, dan 116 sampai 119 untuk sumbu stik.

## Terkait

- [Layout Simple](/wiki/simple-layout/)
- [Kontroler MIDI](/wiki/midi-controllers/)
- [Pengaturan](/wiki/settings/)
