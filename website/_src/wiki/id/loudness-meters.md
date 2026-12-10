---
source: e5e47ce72e
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Meter fader menunjukkan seberapa keras suara pada satu saat. Untuk menilai satu lagu utuh, kamu juga perlu tahu seberapa keras lagu itu terasa dari waktu ke waktu. LYNX SHARE punya keduanya: meter puncak di Mixer dan meter loudness yang mengikuti standar yang dipakai stasiun siaran dan layanan streaming (ITU-R BS.1770-4, seperti di EBU R 128).

## Istilah-istilahnya

| Nama | Artinya |
|---|---|
| Peak | Level tertinggi dari satu sample. Meter Mixer menampilkannya, dengan hold singkat dan lampu clip merah |
| True peak (dBTP) | Level tertinggi yang dicapai suara di antara sample, ditemukan dengan oversampling 4 kali. Bisa lebih tinggi daripada sample peak, dan inilah yang bisa membuat converter atau encoder MP3 mengalami clipping |
| LUFS | Loudness unit, relatif terhadap full scale. Suara dibobot seperti cara telinga mendengar, jadi bass dihitung lebih kecil. Makin tinggi (makin dekat ke 0) makin keras |
| Momentary | Loudness selama 0,4 detik terakhir |
| Short-term (`S`) | Loudness selama 3 detik terakhir |
| Integrated (`I`) | Loudness seluruh lagu sejak reset terakhir. Keheningan dan bagian yang sangat pelan tidak dihitung |
| LRA | Loudness range: seberapa jauh loudness bergerak sepanjang lagu, dalam LU. Master pop yang rata punya rentang kecil, mix film punya rentang besar |
| Correlation | Seberapa sejalan sisi kiri dan kanan: +1 berarti mono, 0 berarti lebar, di bawah 0 berarti berlawanan fase dan pemutaran mono kehilangan suara |

## Mengukur Master

1. Buka `Opsi › Mixer` dan nyalakan `Pengukur loudness di samping Master (LYNX)`. Pengaturan ini juga ada di menu Mixer.
2. Putar seluruh lagu, dengan Master tidak masuk zona merah.
3. Baca `S`, `I`, dan `TP` di panel di samping strip Master. `S` adalah loudness short-term, `I` loudness integrated sejak reset terakhir, dan `TP` true peak. Klik `Reset` untuk memulai lagi.

Panel menggambar bar dengan garis melintang pada bar untuk loudness integrated. Sebuah nilai tidak menampilkan apa-apa sampai cukup banyak suara terukur, minimal 3 detik untuk nilai short-term. Meter ini mati secara bawaan dan tidak memakai CPU saat mati.

Menu `Tampilan` Mixer juga punya `Nilai puncak di bawah meter (LYNX)`, yang mencetak puncak tertinggi di bawah tiap strip, dan `Bilah korelasi (LYNX)`. `Alt+click` pada sebuah meter menghapus semua lampu clip dan peak hold sekaligus.

## Meter lengkap di Apex Limiter

Klik `LUFS` di Apex Limiter untuk melihat loudness momentary, short-term, dan integrated, rentang loudness, dan peak. Kotak `Target loudness` menggambar sebuah garis pada bar. Pilihannya adalah `-23 LUFS`, `-18 LUFS`, `-16 LUFS`, `-14 LUFS`, `-11 LUFS`, dan `-9 LUFS`. Sebuah sakelar memilih antara sample peak dan true peak, dan `Reset` memulai pengukuran lagi. Lihat [Plugin](/wiki/plugins/).

## Berapa yang dituju

| Tempat diputar | Target umum |
|---|---|
| Layanan streaming | Sekitar -14 LUFS integrated. Banyak di antaranya menurunkan volume lagu yang lebih keras ke level ini |
| Siaran, TV dan radio di Eropa | -23 LUFS integrated (EBU R 128) |
| Master klub atau unduhan yang keras | -11 sampai -9 LUFS, yang menyisakan sedikit dynamic range |
| Semuanya | True peak di bawah -1 dBTP, supaya file hasil konversi tidak clipping |

Target adalah panduan, bukan hukum. Tiap layanan berbeda, dan mereka mengubahnya. Periksa target layanan tempat kamu mengirim. Angka yang lebih rendah bukan berarti lagu yang lebih buruk: jika kamu membidik terlalu keras, kamu kehilangan punch, dan layanan itu tetap menurunkan volumenya.

Untuk mencapai target, mix dengan meter menyala, lalu pakai limiter atau `File › Ekspor › Master...` (`Ctrl+Alt+M`). Ekspor Master menawarkan `-9 LUFS`, `-11 LUFS`, `-14 LUFS`, `-16 LUFS`, dan `-23 LUFS`. Ekspor ini menjaga puncak di bawah -1 dB true peak dan memberi tahu apa yang dilakukannya, misalnya `Mastered: -16 LUFS -> -14 LUFS, true peak -1.2 dBTP`.

## Terkait

- [Mixer](/wiki/mixer/)
- [Ekspor](/wiki/exporting/)
- [Dasar-dasar mixing](/learn/mixing-basics/)
