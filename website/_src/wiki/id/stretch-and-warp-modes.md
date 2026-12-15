---
source: 548099bc59
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Untuk memutar sample pada tempo lain tanpa mengubah nadanya, LYNX SHARE meregangkannya (time-stretch). Ada beberapa cara untuk itu dan masing-masing cocok untuk jenis suara yang berbeda. Hasilnya dirender di latar belakang dan disimpan di cache, jadi pemutaran pertama setelah ada perubahan bisa butuh sesaat.

## Tempat memilih mode

| Tempat | Mode yang tercantum |
|---|---|
| Jendela Channel settings, bagian `Time stretching`, kotak `Mode` | `Resample`, `Umum`, `Drum / transien`, `Vokal / mono`, `Beat`, `Nada`, `Tekstur`, `Kompleks` |
| Clip view sebuah audio clip di [layout Clip-launch](/wiki/layouts/), kotak mode warp | `Beat`, `Nada`, `Tekstur`, `Re-Pitch`, `Kompleks`, `Complex Pro`, lalu di bawah garis pemisah `Umum`, `Drum / transien`, `Vokal / mono` |
| `Alat › Makro › Ubah semua saluran clip audio ke` dan `Ubah saluran clip audio terpilih ke` | `Resample`, `Umum`, `Drum / transien`, `Vokal / mono`, `Beat`, `Nada`, `Tekstur`, `Kompleks` untuk semua audio clip atau untuk yang dipilih |

Di layout Clip-launch, tombol `Warp` menyalakan atau mematikan pengikutan tempo. Saat mati, sample diputar pada kecepatannya sendiri. Perubahan mode di sana hanya memengaruhi clip itu: jika clip lain memutar audio yang sama, clip itu mendapat salinannya sendiri.

## Mode-mode

| Mode | Paling cocok untuk | Catatan |
|---|---|---|
| `Resample` (`Re-Pitch` di clip view) | Suara yang perubahan nadanya tidak masalah, seperti efek melambat ala pita kaset, riser, atau efek suara | Kecepatan dan nada berubah bersamaan. Tanpa artefak peregangan dan paling ringan untuk CPU |
| `Umum` | Mix penuh, chord, pad, apa saja dengan banyak suara sekaligus | Mode serbaguna ala FL. Lagu FL yang diimpor dengan sample keep-pitch biasanya diputar dengan mode ini |
| `Drum / transien` | Loop drum dan suara perkusif, petikan | Menjaga attack tetap tajam. Pakai ini sebagai ganti `Umum` saat kamu mempercepat loop drum cukup jauh |
| `Vokal / mono` | Satu suara atau satu instrumen, seperti baris nyanyian atau bass | Halus untuk suara tunggal. Bukan untuk mix penuh |
| `Beat` | Loop ritmis dengan pukulan yang jelas | Memotong audio menjadi potongan dan menggeser potongannya. Pengaturan: `Pertahankan` (tempat memotong: di transient atau pada grid dari 1 bar sampai 1/32), `Loop Off / Loop Forward / Loop Back-and-Forth` untuk apa yang mengisi celah saat diperlambat, dan `Envelope transien` (fade pada tiap potongan) |
| `Nada` | Garis melodi tunggal, bass, instrumen solo | Disetel untuk suara bernada. Pengaturan: `Ukuran grain` |
| `Tekstur` | Pad, ambience, suara berisik atau kompleks, efek kreatif | Peregangan granular. Pengaturan: `Ukuran grain` dan `Flux` (seberapa besar waktu grain bervariasi secara acak) |
| `Kompleks` | Lagu utuh dan materi yang sudah di-mix | Mode umum untuk mix utuh. Bisa melunakkan pukulan drum pada peregangan besar |
| `Complex Pro` | Lagu utuh yang juga kamu transpose | Menambahkan `Forman` (seberapa banyak karakter suara dipertahankan saat ditranspose) dan `Envelope`. Hanya di clip view |

## Tips

- Mulailah dengan mode yang cocok dengan suaranya. Jika hasilnya kabur, coba mode berikutnya di tabel.
- Perubahan tempo kecil (sekitar 10 persen ke kedua arah) berhasil di hampir semua mode. Peregangan besar memperlihatkan perbedaannya.
- Untuk loop drum yang dipercepat sampai dua kali lipat, `Drum / transien` atau `Beat` lebih tahan daripada `Umum`.
- `Re-Pitch` tidak punya transposisi sendiri, karena nadanya mengikuti kecepatannya.
- `Tekstur` dan `Complex Pro` punya pengaturan `Classic` dan `Terukur` untuk perilaku lama dan baru. Proyek yang disimpan sebelum 0.1.30 tetap memakai `Classic`. Pekerjaan baru memakai `Terukur`.

## Saat tempo terbaca setengah atau dua kali lipat

Detektor tempo bisa mendengar sebuah loop pada setengah atau dua kali kecepatan aslinya: beat 140 BPM terbaca 70 BPM, atau groove 85 BPM terbaca 170 BPM. Klip lalu mengikuti proyek pada kecepatan yang salah, dan ketukannya jatuh di setiap garis grid kedua atau di antara garis.

- Di `Analisis sample` (`Alat › Analisis sample...`), `÷2` dan `×2` di samping tempo membagi dua atau menggandakan bacaan sebelum Anda memakainya.
- `Deteksi tempo` menanyakan rentang tempo yang paling mungkin untuk sample itu. Pilih rentang yang memuat tempo aslinya, atau ketik tempo.
- `Auto-warp` lebih dulu memakai tempo yang tertulis di nama file, misalnya `loop 140 bpm`. Tanpa itu, loop sampai satu menit dibaca sebagai 1, 2, 4, 8 ketukan atau lebih, jumlah yang paling dekat dengan tempo proyek. Jadi atur tempo proyek dekat dengan tempo loop, atau tulis tempo di nama file, sebelum menjalankannya. Jika penanda masih jatuh di setiap ketukan kedua, batalkan dengan `Ctrl+Z`, perbaiki tempo, lalu jalankan lagi.

## Mode FL Studio dan proyek

FL Studio mencantumkan lebih banyak mode stretch daripada LYNX SHARE. Dalam proyek dari FL Studio, sebuah audio clip mempertahankan nama modenya dan kembali ke `.flp` tanpa berubah, tetapi diputar dengan mode LYNX SHARE yang paling mendekati: mode umum sebagai `Umum`, mode drum atau transient sebagai `Drum / transien`, mode mono atau ucapan sebagai `Vokal / mono`. Mode slice diputar seperti `Drum / transien`. Suaranya tidak akan identik dengan milik FL Studio, karena enginenya berbeda.

Set Live mempertahankan mode warp dan marker warp tiap clip lewat impor dan ekspor `.als`, lihat [Pindahan dari Ableton Live](/wiki/coming-from-ableton/) dan [Mengimpor proyek](/wiki/importing-projects/).

## Terkait

- [Playlist](/wiki/playlist/)
- [Channel rack](/wiki/channel-rack/)
- [Pindahan dari Ableton Live](/wiki/coming-from-ableton/)
