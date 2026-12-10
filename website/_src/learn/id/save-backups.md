---
source: 46951eab95
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
## Save as

![Proyek disimpan sebagai My beat](/assets/img/learn/save-backups-1.webp)

1. Pilih `File › Simpan sebagai...` dan beri nama proyek. Proyek LYNX (.lynx) menyimpan pattern, Mixer, plugin beserta pengaturannya, dan menunjuk ke sample dan rekamannya, yang tetap menjadi file tersendiri.
2. Setelah itu `File › Simpan` (`Ctrl+S`) menyimpan menimpanya. File yang digantikan masuk ke cadangan.

## Save new version

![Disimpan sebagai versi baru](/assets/img/learn/save-backups-2.webp)

1. Mencoba ide? `File › Simpan versi baru` (`Ctrl+N` di Pattern layout, seperti di FL Studio; `Ctrl+Alt+S` di setiap layout) menyimpan proyek sebagai My beat_2, di samping yang pertama, dan kamu terus bekerja di dalamnya.
2. LYNX juga menulis cadangan saat kamu bekerja, jadi crash atau kesalahan tidak terlalu merugikan.

## Versi dan cadangan

![Jendela Versions](/assets/img/learn/save-backups-3.webp)

1. `File › Versi...` mencantumkan versi tersimpan dan cadangan proyek ini, yang terbaru di atas.
2. Pilih satu dan klik `Buka sebagai salinan`: ia terbuka sebagai proyek baru yang belum disimpan, dan file aslinya tidak berubah. `Label...` menambahkan catatan padanya.
3. `File › Kembalikan ke cadangan terakhir...` mengganti proyek yang terbuka dengan cadangan terbarunya. File proyeknya sendiri baru berubah saat kamu menyimpan.

## Simpan salinan untuk LYNX yang lebih lama

Teman yang memakai LYNX SHARE lebih lama tidak selalu bisa membuka proyek dari versi yang lebih baru, dan proyek yang disimpan versi lebih baru mungkin tidak terbuka setelah kamu kembali ke versi lama. Untuk keduanya, buat salinan untuk versi yang lebih lama.

1. Buka proyek dan pilih `File › Simpan salinan untuk LYNX yang lebih lama...`.
2. Di bawah `Untuk`, pilih rilisnya, misalnya `LYNX SHARE 0.1.33`. Jendela mencantumkan apa yang tidak bisa dipertahankan rilis itu. Perubahan suara dicantumkan lebih dulu di bawah `Mungkin terdengar berbeda di sana:`, lalu `Dihilangkan (suara tetap):`. Jika tertulis `Tidak ada yang hilang`, salinan memuat seluruh proyek.
3. Klik `Simpan salinan...` dan pilih tempat menyimpannya.

Proyek yang terbuka dan filenya tidak diubah. Salinannya adalah file `.lynx` biasa. Efek atau instrumen yang tidak dimiliki rilis lama diganti dengan stand-in yang dimatikan atau polos di tempatnya, sehingga slot sesudahnya tetap berurutan. Daftar menunjukkan kasus-kasus ini.

Jendela menawarkan rilis yang mengubah format proyek: 0.1.33, 0.1.32, 0.1.31, 0.1.30, 0.1.28, dan 0.1.27. Rilis yang tidak ada di daftar (0.1.29 dan semua sebelum 0.1.27) tidak ditawarkan.

## Pindahkan proyek ke komputer lain

1. Sample dan rekaman adalah file di samping `.lynx`, bukan di dalamnya. `File › Kumpulkan semua dan simpan` menyalin yang berasal dari luar folder proyek ke dalamnya lalu menyimpan; centang `File › Selalu kumpulkan dan simpan` untuk melakukannya setiap kali menyimpan.
2. `File › Ekspor › Paket loop zip...` menulis satu `.zip` berisi proyek dan setiap file yang dipakainya: salin file itu ke komputer lain.
3. `File › Buka folder proyek` menunjukkan di mana proyek dan file-filenya berada.

Lihat juga [Undo dan riwayat](/wiki/undo-history/).
