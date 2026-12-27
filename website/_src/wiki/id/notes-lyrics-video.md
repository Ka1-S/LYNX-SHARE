---
source: 34e958171d
review: machine-translated, native review due in 0.1.36 (round 190zc-D); export with video, sections, converter: machine-translated in round 193c, native review due in 0.1.36
---
LYNX SHARE menyimpan teks dan gambar bersama lagu: catatan Anda, lirik lagu, dan video untuk mengiringi kerja Anda. Semuanya disimpan di proyek.

## Catatan

Buka jendela catatan dari menu `Tampilan`. Kotak di atasnya memilih milik siapa catatan itu: `Proyek ini`, track Playlist yang dipilih, insert Mixer yang dipilih, penanda terakhir di playhead atau sebelumnya, atau klip Playlist yang dipilih. Teksnya mengikuti pilihan, jadi setiap track, insert, penanda, dan klip menyimpan catatannya sendiri.

- `Pasang` menaruh jendela di samping Playlist, dan `Lepas` membukanya lagi di jendelanya sendiri.
- Catatan proyek adalah teks yang sama dengan panel lirik dan komentar proyek. Di `.flp`, itu adalah komentar FL Studio.

## Lirik

`Tampilan › Lirik` membuka panel untuk lirik lagu, dengan bagian-bagian dan jumlah kata. Di tata letak Simple, tombol `Lirik` di bilah judul timeline membukanya. Biarkan terbuka saat merekam agar lirik ada di depan Anda.

## Video

1. Pilih `File › Impor › File video...`. Videonya masuk ke track video di Playlist.
2. Klik kanan header track video dan pilih `Buka jendela video`, atau pilih `Jendela video` di menu `Tampilan`. Gambarnya diputar seirama dengan lagu dan mengikuti posisi putar saat Anda menyeretnya.
3. Klik kanan klip video untuk `Ekstrak suara ke clip audio`, atau seret tepinya untuk memangkasnya. `Alt` saat menyeret lepas dari grid frame.

Di bawah gambar ada satu frame mundur, putar / berhenti, dan satu frame maju, timecode, dan nomor frame. Tombol panah kiri dan kanan berpindah satu frame selama jendela video sedang aktif, dan tombol spasi memutar seperti di jendela utama. Nomornya menghitung frame dari awal lagu dengan frame rate proyek, juga di tempat timecode drop-frame melewatkan nomor.

Klik kanan jendela video untuk `Pertahankan rasio aspek`, `Selalu di atas`, `Layar penuh`, dan `Timecode di gambar`. Jendelanya kembali dengan ukuran dan tempat yang sama saat Anda membuka proyek lagi.

Impor memakai dekoder sistem di Windows dan macOS, dan butuh FFmpeg di Linux. Untuk menulis ulang video bersama mix Anda, centang `Video (MP4)` di bawah `Simpan juga` di jendela ekspor. Itu butuh FFmpeg di semua sistem. Lihat [Ekspor](/wiki/exporting/) dan [Pemecahan masalah](/wiki/troubleshooting/).

## Terkait

- [Tata letak](/wiki/layouts/)
- [Format file](/wiki/file-formats/)
- [Pindahan dari BandLab, FL Studio Mobile, atau GarageBand](/wiki/coming-from-bandlab/)
