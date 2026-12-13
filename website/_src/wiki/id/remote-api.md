---
source: 55d17b6da5
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Remote API adalah antarmuka lokal kecil untuk skrip, editor, dan program lain. Dengannya, sebuah program di komputermu bisa membaca proyek yang terbuka, memutar dan menghentikan, mengubah tempo, dan mengedit pattern, channel, plugin, dan Playlist. Ini ditujukan bagi orang yang menulis alatnya sendiri. Kamu tidak memerlukannya untuk membuat musik.

Fitur ini mati secara bawaan, dan berbeda dengan [tautan kontroler](/wiki/midi-controllers/) yang mengikat sebuah knob ke kontroler MIDI.

## Menyalakannya

1. Buka `Opsi › Pengaturan umum...`.
2. Di bagian `Kendali jarak jauh`, centang `Izinkan aplikasi lain di PC ini mengontrol LYNX (Remote API)`.
3. Baris di bawahnya berbunyi `Kendali jarak jauh aktif — klien lokal dapat membaca dan mengedit proyek ini.`

Hapus centangnya untuk menghentikan. Listener lalu ditutup dan file yang memungkinkan program menemukannya dihapus. Program yang menjalankan LYNX SHARE untukmu bisa mengatur `LYNX_CONTROL_ENABLED=1` sebagai gantinya.

## Apa yang membuatnya aman

- Ia hanya mendengarkan di `127.0.0.1`, komputermu sendiri. Tidak ada di jaringan yang bisa menjangkaunya. Lihat [Privasi dan mode offline](/wiki/privacy-offline/).
- Sebuah program harus membuktikan bahwa ia tahu rahasia yang ditulis LYNX SHARE ke file privat di folder pengaturan (`control/connection.json`) setiap kali listener mulai. Hanya pengguna milikmu sendiri yang bisa membaca file itu. Perlakukan seperti kata sandi: jangan pernah menempelkannya ke chat atau prompt.
- Program yang mengedit proyek harus menyebutkan proyek mana dan revisi mana yang dibacanya. Kalau kamu mengubah sesuatu dalam sementara itu, edit ditolak dengan kode `changed` dan tidak ada yang ditulis.
- Perubahan ditolak saat kamu merekam atau menahan mouse pada sebuah kontrol. Sebagian besar edit pada pattern, channel, plugin, dan Playlist juga mengharuskan pemutaran berhenti.
- Setiap edit yang diterima adalah satu langkah di [riwayat undo](/wiki/undo-history/), jadi kamu bisa membatalkannya.

## Untuk developer

Deskripsi lengkapnya ada di [docs/REMOTE_CONTROL.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/docs/REMOTE_CONTROL.md): handshake, setiap operasi, batasan, dan kode error. `examples/remote_control.py` di source adalah klien yang hanya memakai pustaka standar Python. Secara bawaan ia hanya membaca status.

## Terkait

- [Controller MIDI](/wiki/midi-controllers/)
- [Pengaturan](/wiki/settings/)
- [Command line](/wiki/command-line/)
