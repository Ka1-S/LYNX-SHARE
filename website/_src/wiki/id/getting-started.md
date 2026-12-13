---
source: a82c560f81
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
LYNX SHARE adalah DAW gratis dan open-source untuk Windows, macOS, dan Linux dengan tiga layout dalam satu program. Bawaannya adalah alur kerja FL Studio: kamu memprogram pattern di Channel rack dan Piano roll, menyusunnya di Playlist, dan memixnya di Mixer. Clip-launch layout meluncurkan clip dan scene dari sebuah grid, bergaya Ableton Live, dan Simple layout memadukan gaya satu jendela BandLab yang mudah didekati dengan cara kerja FL Studio Mobile. `Tampilan › Gaya tata letak` beralih di antaranya kapan saja. Program ini membuka proyek FL Studio (`.flp`), set Ableton Live (`.als`), proyek FL Studio Mobile (`.flm`), file DAWproject, proyek GarageBand dan BandLab, serta modul tracker, mengekspor `.flp`, `.als`, `.dawproject`, dan `.flm`, dan menyimpan format `.lynx` miliknya sendiri.

Ini masih beta. Harap maklum jika ada bug, dan simpan sesering mungkin.

## Menjalankannya

1. Periksa tabel di bawah untuk memastikan sistemmu didukung.
2. Unduh dan instal. [Instalasi](/wiki/install/) berisi langkah untuk tiap sistem.
3. Jalankan. Kartu selamat datang menanyakan dari mana kamu berasal dan membuka layout yang sesuai dalam satu klik. Kartu ini juga mengatur bahasa, menguji suara, dan menanyakan apakah perlu memeriksa pembaruan, sementara folder plugin dipindai di latar belakang. `Pengaturan lainnya (driver audio, folder plugin)...` membuka wizard penyiapan lengkap, juga lewat `Opsi › Wizard penyiapan (bahasa, audio, folder plugin)...`.
4. Jika kamu tidak mendengar apa-apa, buka [Pengaturan audio](/wiki/audio-setup/).
5. Baca [Tur jendela](/wiki/tour/), lalu buat [Lagu pertamamu](/wiki/first-song/).

## Yang kamu butuhkan

| Sistem | Persyaratan |
|---|---|
| Windows | Windows 10 atau 11, 64-bit |
| macOS | macOS 11 Big Sur atau lebih baru, Intel atau Apple silicon |
| Linux | x86_64 atau arm64 dengan glibc 2.35 atau lebih baru (Ubuntu 22.04+, Debian 12+, Fedora 36+, Arch atau Manjaro terbaru; arm64 juga di Raspberry Pi 4 atau 5 dengan OS 64-bit), X11 atau XWayland |

Kamu tidak perlu audio interface. LYNX SHARE memutar lewat perangkat suara yang sudah dipakai sistemmu. Kamu juga tidak perlu FL Studio. Jika FL Studio terinstal di komputer yang sama, LYNX SHARE menemukan sample-nya dan memakai file plugin yang sama untuk proyek `.flp`.

Plugin pihak ketiga bersifat opsional. LYNX SHARE punya instrumen dan efeknya sendiri, tercantum di [katalog](/instruments-and-effects/).

## Menyimpan pekerjaan

`Ctrl+S` menyimpan, `Ctrl+Shift+S` menyimpan dengan nama baru, dan `Ctrl+Alt+S` menyimpan versi baru (Song_2, Song_3, dan seterusnya); di Pattern layout `Ctrl+N` juga melakukannya, seperti di FL Studio. Ada autosave, yang bisa dijangkau lewat `File › Buka folder simpan otomatis` dan `File › Kembalikan ke cadangan terakhir...`.

`File › Baru dari template` punya empat titik awal: Empty, Basic beat, Trap with 808, dan House.

## Proyek demo

Installer dan zip Windows, `.dmg` macOS, dan `.tar.gz` Linux menyertakan proyek demo, `Demo.lynx`. Buka dengan `File › Buka...` (`Ctrl+O`). Di Windows file itu ada di folder instalasi, di samping `LYNX.exe`.

Kamu juga bisa membuatnya dari terminal. Lihat [Command line](/wiki/command-line/).

```
LYNX.exe --showcase out.lynx
```

## Selanjutnya ke mana

| Kamu ingin | Baca |
|---|---|
| Memilih layout | [Tata letak](/wiki/layouts/), [Simple layout](/wiki/simple-layout/) |
| Mempelajari tiap jendela | [Channel rack](/wiki/channel-rack/), [Piano roll](/wiki/piano-roll/), [Playlist](/wiki/playlist/), [Mixer](/wiki/mixer/), [Browser](/wiki/browser/) |
| Membuka proyek dari program lain | [Pindahan dari FL Studio](/wiki/coming-from-fl-studio/), [Pindahan dari Ableton Live](/wiki/coming-from-ableton/) |
| Memakai plugin VST, CLAP, LV2, atau AU milikmu | [Plugin](/wiki/plugins/) |
| Mencari sebuah tombol | [Pintasan](/wiki/shortcuts/) |
| Memperbaiki masalah | [Pemecahan masalah](/wiki/troubleshooting/) dan [FAQ](/faq/) |

## Perlu diketahui

- File programnya bernama `LYNX.exe` di Windows dan `LYNX` di macOS dan Linux. Folder pengaturannya juga bernama `LYNX`.
- Di Windows dan macOS, peluncuran pertama bisa menampilkan peringatan sistem, karena build Windows belum ditandatangani kodenya dan build macOS belum dinotarisasi. [Instalasi](/wiki/install/) menjelaskan apa yang harus diklik.
- Antarmuka berbahasa Inggris secara bawaan pada sistem yang bahasanya tidak dimiliki LYNX SHARE. Kamu bisa mengubahnya di `Opsi › Pengaturan umum...`. Bahasa baru berlaku setelah restart.
- Paket FLEX di proyek FL Studio dienkripsi dan tidak pernah dibuka. Channel-nya mendapat patch synth yang dipilih berdasarkan nama preset.

## Terkait

- [Instalasi](/wiki/install/)
- [Pengaturan audio](/wiki/audio-setup/)
- [Tur jendela](/wiki/tour/)
- [Lagu pertamamu](/wiki/first-song/)
- [Unduh](/download/)
- [Lagu demo dan konten bawaan](/wiki/demo-content/)
- [Tips performa](/wiki/performance-tips/)
