---
source: 81cb31fc74
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
LYNX SHARE sering diperbarui. Ia bisa memberi tahu saat versi baru keluar, memasangnya, dan mengembalikan versi sebelumnya kalau yang baru tidak cocok untukmu. Tidak ada akun dan tidak ada server LYNX di sini: daftar versi datang dari halaman rilis publik proyek di GitHub.

## Cara kerja pemeriksaan

Saat pertama kali kamu menjalankan LYNX SHARE, kartu selamat datang menampilkan `Periksa pembaruan secara otomatis`, dalam keadaan tercentang. Tidak ada yang ditanyakan sebelum kamu menjawab kartu itu. Sesudahnya, beberapa detik setelah setiap start, LYNX SHARE membaca daftar rilis dan membandingkan nomor terbaru dengan miliknya. Daftar disimpan selama tiga jam, jadi pemeriksaan bertanya paling banyak sekali dalam waktu itu.

Kalau ada versi yang lebih baru, sebuah bar di bawah toolbar berbunyi `LYNX SHARE <version> sudah tersedia`. Bar itu punya `Yang baru`, tombol `Perbarui` (atau `Unduh...`, lihat di bawah), `Lewati versi ini`, dan tombol tutup yang menyembunyikan bar sampai program dimulai lagi. `Bantuan › Yang baru di versi ini...` membuka catatan rilis di situs web.

Untuk mematikan pemeriksaan otomatis, buka `Opsi › Pengaturan umum...` dan hapus centang `Periksa pembaruan secara otomatis` di bagian `Pembaruan`. `Periksa sekarang` di sana dan `Bantuan › Periksa pembaruan...` memeriksa kapan saja. Kalau pemeriksaan gagal, hanya pemeriksaan manual yang memberitahumu; yang otomatis tetap diam.

## Channel

`Opsi › Pengaturan umum...` punya dua channel di bawah `Pembaruan`. `Stabil (hanya rilis final)` hanya menawarkan versi final. `Beta (termasuk versi uji)` juga menawarkan versi uji, yang datang lebih cepat dan bisa punya lebih banyak bug. Sampai kamu memilih, versi uji mengikuti Beta dan versi final mengikuti Stabil. LYNX SHARE hanya menawarkan versi yang nomornya lebih tinggi dari milikmu. Sebuah build dan rilisnya sendiri adalah versi yang sama, jadi 0.1.34 tidak ditawari 0.1.34-beta.

## Yang dilakukan `Perbarui`

| Build-mu | Yang terjadi |
|---|---|
| Installer Windows | Mengunduh installer baru, meminta menyimpan proyekmu, memasangnya, dan mulai lagi |
| Zip portable Windows | Mulai 0.1.36: mengunduh versi baru, meminta menyimpan proyekmu, mengganti file programnya, dan mulai lagi. File milikmu di folder itu tetap ada. Kalau foldernya tidak bisa ditulisi, zip masuk ke folder Downloads-mu |
| macOS | Mengunduh versi baru, meminta menyimpan proyekmu, mengganti aplikasinya, dan mulai lagi. Kalau folder aplikasinya tidak bisa ditulisi, `.dmg` masuk ke folder Downloads-mu |
| AppImage Linux | Memperbarui file AppImage di tempat, mengunduh hanya yang berubah kalau bisa |
| `.tar.gz` Linux | `Unduh...` membuka halaman rilis di browsermu |
| Microsoft Store | Store yang memperbaruinya. Build ini tidak punya pemeriksaan dan tidak punya bar pembaruan |

Setiap unduhan diperiksa terhadap `SHA256SUMS.txt` rilisnya sebelum dipakai. File yang rusak ditolak. Setelah pembaruan AppImage, bar menawarkan `Hapus salinan lama...` dan bertanya dulu.

## Kembali ke versi sebelumnya

`Bantuan › Kembali ke <version>...` (juga `Opsi › Pengaturan umum...`, `Pembaruan`) memasang versi yang kamu pakai sebelum pembaruan terakhir. Kalau LYNX SHARE tidak mengetahuinya, itemnya berbunyi `Kembali ke versi sebelumnya...` dan memilih rilis terbaru yang lebih lama dari milikmu.

1. Pilih item itu. LYNX SHARE menyebutkan versi mana yang akan dipasang.
2. Klik `Kembali`. Proyekmu disimpan dulu dan dibuka lagi setelah restart.
3. Versi lama dimulai. Pemeriksaan otomatis tidak langsung menawarkan lagi versi yang kamu tinggalkan. `Bantuan › Periksa pembaruan...` tetap menawarkannya.

Proyek yang disimpan dengan versi lebih baru tetap bisa dibuka di versi yang lebih lama. LYNX SHARE memberi tahu kalau sebuah proyek berasal dari versi yang lebih baru. Kalau ada sesuatu di dalamnya yang tidak dikenal di sana, pakai `File › Simpan salinan untuk LYNX yang lebih lama...` sebelum kamu kembali (lihat [Menyimpan, versi, dan cadangan](/learn/save-backups/)).

## Offline

Dengan `LYNX_OFFLINE=1` atau opsi `--offline`, tidak ada yang diperiksa atau diunduh. Lihat [Privasi dan mode offline](/wiki/privacy-offline/).

## Terkait

- [Instal dan perbarui](/wiki/install/)
- [Privasi dan mode offline](/wiki/privacy-offline/)
- [Pembaruan](/updates/)
- [Pemecahan masalah](/wiki/troubleshooting/)
