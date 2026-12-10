---
source: 635e7ab650
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
FL Studio membuka satu proyek pada satu waktu. LYNX SHARE bisa membuka beberapa proyek berdampingan, misalnya untuk menyalin satu bagian dari lagu lama ke lagu baru. Setiap proyek punya jendelanya sendiri.

## Membuka proyek kedua

1. Pilih `File › Buka di jendela baru`.
2. Pilih `Buka...` untuk sebuah file, `Proyek awal` untuk proyek baru, atau salah satu proyek terbarumu.
3. Jendela LYNX SHARE kedua terbuka dengan proyek itu. Yang pertama tetap seperti semula.

Setiap jendela adalah program terpisah. Jika salah satunya crash, yang lain tetap berjalan. Menutup satu jendela tidak menutup yang lain.

## Berpindah antar jendela

Saat lebih dari satu jendela terbuka, menu `Jendela` muncul sebelum `Bantuan`. Menu ini mendaftar jendela yang terbuka berdasarkan nama proyek, dengan `(this window)` pada jendela saat ini. Klik sebuah nama untuk membawa jendela itu ke depan. Proyek yang sedang diputar lewat sebuah perangkat menyebutkannya di samping namanya.

`Buka di jendela baru...` juga ada di menu ini.

## Hanya satu jendela yang memutar

Sebuah perangkat audio hanya bisa dipakai satu program pada satu waktu, jadi hanya satu jendela yang memutar. Di jendela lain, sebuah bar menampilkan `<device> plays in another LYNX SHARE window (<project>): only one program can use this audio device at a time.`

Untuk mendengar proyek lain:

1. Klik `Jadikan jendela ini yang berbunyi` pada bar, atau pilih di menu `Jendela`.
2. Jendela yang tadi memutar melepaskan perangkat, dan jendela ini mengambilnya.

Jika jendela lain sedang merekam atau merender, ia menolak dan sebuah petunjuk menyebutkannya. Coba lagi setelah selesai. Saat jendela yang tadi memutar ditutup, jendela berikutnya yang menginginkan perangkat mengambilnya.

## Menyalin antar jendela

Salin dan tempel lewat clipboard sistem, jadi kamu bisa menyalin not, clip, atau channel di satu jendela dan menempelkannya di jendela lain.

## Perlu diketahui

- Jangan buka file proyek yang sama di dua jendela. Keduanya bisa menyimpan, dan penyimpanan terakhir yang menang.
- Klik ganda file `.lynx` di file manager saat LYNX SHARE berjalan membuka jendela lain di Windows dan Linux. Di macOS, file dibuka di jendela yang sudah berjalan.

## Terkait

- [Pengaturan audio](/wiki/audio-setup/)
- [Instal](/wiki/install/)
- [Sesi online](/wiki/online-sessions/)
