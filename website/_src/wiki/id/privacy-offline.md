---
source: 6efa5a9d61
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
LYNX SHARE tidak punya telemetri, analitik, iklan, akun, ataupun pemeriksaan lisensi. Hampir semuanya tetap di komputermu. Halaman ini mencantumkan beberapa kali ia terhubung, dan cara menghentikan semuanya. Kebijakan lengkapnya ada di [PRIVACY.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/PRIVACY.md).

## Apa yang dihubungi LYNX SHARE

| Apa | Ke mana | Kapan | Cara mematikannya |
|---|---|---|---|
| Pemeriksaan pembaruan | Daftar rilis publik GitHub | Beberapa detik setelah start, paling sering tiap tiga jam, dan hanya jika kamu membiarkannya menyala di kartu selamat datang | `Opsi › Pengaturan umum...`, hapus centang `Periksa pembaruan secara otomatis` |
| Unduhan pembaruan, `Go back to...` | Rilis proyek di GitHub | Hanya saat kamu mengklik | Jangan klik |
| Laporan crash | `lynx-share.com` | Hanya saat kamu mengklik `Kirim`, atau memilih `Selalu kirim` | `Opsi › Pengaturan umum...`, `Laporan crash`, `Jangan pernah kirim` |
| Model stem | Hugging Face | Sekali, hanya setelah kamu memilih `Ekstrak stem dari sample` dan menyetujui unduhan. Audiomu tidak diunggah | Jangan setuju |
| Sesi live | `relay.lynx-share.com` | Hanya selama kamu berada di sesi live. Terenkripsi end-to-end, dan relay tidak bisa membacanya | Tinggalkan sesi |

Sebuah paket (`Kirim proyek...`, `Gabungkan bagian...`) adalah file dan tidak memakai jaringan. Opsi `Kendali jarak jauh` hanya mendengarkan di komputermu sendiri (`127.0.0.1`), dan pemindaian plugin serta sandbox bersifat lokal.

Tautan di menu `Bantuan`, di jendela Support, di `Info proyek`, dan tautan terjemahan hanya membuka browser webmu saat kamu mengkliknya. Browser, bukan LYNX SHARE, yang lalu membuat koneksinya.

Plugin pihak ketiga adalah program lain. Mereka bisa memeriksa lisensi atau membuka toko preset sendiri, juga saat dipindai. LYNX SHARE tidak bisa menghentikannya dari dalam.

## Berjalan offline

Untuk komputer tanpa jaringan, atau sandbox pembuat paket, atur mode offline. Mode ini tetap menyala apa pun kata pengaturan.

- Atur variabel lingkungan `LYNX_OFFLINE=1` (`true`, `yes` dan `aktif` juga berfungsi), atau
- mulai program dengan `--offline`, misalnya `LYNX.exe --offline`.

Maka LYNX SHARE tidak membuka koneksi jaringan apa pun sendiri:

- pemeriksaan pembaruan tidak berjalan, dan `Perbarui` serta `Go back to...` menyatakan bahwa program sedang offline;
- `Mulai sesi live...` dan `Gabung ke sesi live...` diabu-abukan dengan catatan;
- laporan crash tidak pernah dikirim. Ia menunggu di folder pengaturan dan dikirim nanti, jika mode itu mati dan kamu setuju;
- model stem tidak diunduh. Jika sudah terpasang, ia bekerja seperti biasa. Untuk memakainya offline, salin filenya ke folder models.

`Kirim proyek...` dan `Gabungkan bagian...` tetap berfungsi. Mode ini tidak mengubah pengaturan apa pun: tanpa variabelnya, instalasi yang sama berperilaku seperti sebelumnya. Tidak ada saklar untuknya di Settings. LYNX SHARE tidak menyalakan atau mematikannya untukmu.

Tanpa mode ini pun, LYNX SHARE tetap bisa dimulai dan bekerja penuh tanpa jaringan. Tidak ada yang menunggunya saat start, dan pemeriksaan pembaruan yang gagal berjalan diam-diam.

## Terkait

- [Pembaruan, channel, dan kembali ke versi lama](/wiki/updates/)
- [Sesi online](/wiki/online-sessions/)
- [Command line](/wiki/command-line/)
- [Dukung proyek ini](/wiki/support/)
