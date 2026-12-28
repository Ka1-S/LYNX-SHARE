---
source: bafb44841f
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Setiap rilis punya build untuk Windows, macOS, dan Linux di [halaman rilis](https://github.com/Ka1-S/LYNX-SHARE/releases). File-file itu dibangun dari source bertag oleh GitHub Actions dan dicantumkan beserta SHA-256-nya di `SHA256SUMS.txt`. Halaman [Unduh](/download/) menaut ke yang terbaru.

## Instal di Windows

Windows 10 atau 11, 64-bit.

1. Unduh `LYNX-<version>-setup-x64.exe`.
2. Jalankan. Ia hanya terinstal untuk penggunamu dan tidak membutuhkan hak admin.
3. SmartScreen mungkin memperingatkan, karena file eksekusinya belum ditandatangani kodenya. Pilih `More info`, lalu `Run anyway`.
4. Jalankan LYNX SHARE dari menu Start atau pintasan desktop.

Installer menjadikan LYNX SHARE program yang membuka proyek `.lynx`. Ia menawarkan LYNX SHARE di bawah *Open with* untuk file `.flp` tanpa mengubah program bawaan FL Studio.

Ada dua cara lain:

| Cara | File atau tempat | Fungsinya |
|---|---|---|
| Zip portabel | `LYNX-<version>-windows-x64.zip` | Ekstrak di mana saja dan jalankan `LYNX.exe`. Tidak ada yang diinstal. |
| Microsoft Store | [LYNX SHARE di Store](https://apps.microsoft.com/detail/9NQRFBFDCX6N) | Store menginstalnya dan menjaganya tetap mutakhir. |

## Instal di macOS

macOS 11 Big Sur atau lebih baru. Satu `LYNX-<version>-macos-universal.dmg` universal mencakup Intel dan Apple silicon.

1. Buka `.dmg` dan seret LYNX SHARE ke *Applications*.
2. Aplikasi ini tidak dinotarisasi oleh Apple dan tidak punya tanda tangan Developer ID, jadi peluncuran pertama butuh langkah tambahan. Klik kanan (atau Control-klik) LYNX SHARE di *Applications*, pilih *Open*, lalu *Open* sekali lagi.
3. Di macOS 15 Sequoia atau lebih baru, coba buka sekali, lalu masuk ke *System Settings › Privacy & Security* dan klik *Open Anyway*.

Alternatif lewat Terminal:

```
xattr -dr com.apple.quarantine /Applications/LYNX.app
```

macOS meminta akses mikrofon saat pertama kali kamu merekam.

## Instal di Linux

x86_64 dengan glibc 2.35 atau lebih baru (Ubuntu 22.04+, Debian 12+, Fedora 36+, Arch atau Manjaro terbaru). LYNX SHARE membutuhkan X11 atau XWayland. Audio lewat PipeWire, JACK, atau ALSA, dan tidak ada yang perlu diinstal tambahan untuk itu.

AppImage (`LYNX-<version>-x86_64.AppImage`):

```
chmod +x LYNX-*.AppImage
./LYNX-*.AppImage
```

Beberapa distribusi membutuhkan libfuse2 untuk menjalankan AppImage (`libfuse2` di Ubuntu 22.04, `libfuse2t64` di 24.04, `fuse2` di Arch, `fuse-libs` di Fedora). Pada awal pertama, wizard penyiapan menawarkan untuk menambahkan LYNX SHARE ke menu aplikasi dan membuka file `.lynx` dengannya. Kamu bisa mengubahnya nanti di `Opsi › Pengaturan umum...`, atau dari terminal dengan `./LYNX-*.AppImage --menu-entry on` (atau `nonaktif`).

Jika kamu lebih suka tidak memasang libfuse2, pakai `LYNX-<version>-linux-x86_64.tar.gz`: ekstrak lalu jalankan `./install.sh`. Itu menginstal LYNX SHARE untuk penggunamu di bawah `~/.local` beserta entri menu, ikon, dan jenis file `.lynx`.

Flatpak bisa di-build dari `.tar.gz` yang sama dengan `resources/linux/com.lynx_share.LYNX.flatpak.yml` di source (kontribusi dari TheAifam5). Flatpak ini belum ada di Flathub, jadi kamu mem-build-nya sendiri dan mem-build-nya lagi untuk setiap rilis. Ia memakai PipeWire atau JACK melalui PipeWire, MIDI melalui sequencer ALSA, dan menemukan plugin di folder home-mu serta yang terpasang sebagai ekstensi Flatpak LinuxAudio. Langkah-langkahnya ada di [docs/LINUX.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/docs/LINUX.md#flatpak).

## Lokasi penyimpanan pengaturan

| Sistem | Folder pengaturan |
|---|---|
| Windows | `%APPDATA%\LYNX` |
| macOS | `~/Library/Application Support/LYNX` |
| Linux | `~/.config/LYNX` (atau di bawah `$XDG_CONFIG_HOME`) |

Folder itu menyimpan opsimu, bahasa yang dipilih (`language.txt`), pintasanmu (`keys.json`), folder pluginmu (`plugin-folders.txt`), dan daftar plugin yang telah dipindai (`plugins.xml`).

## Pembaruan

Saat dijalankan, LYNX SHARE menanyakan nomor versi terbaru ke GitHub. Tidak ada data tentangmu yang dikirim. Ketika versi baru rilis, sebuah bilah menampilkan `LYNX SHARE <version> sudah tersedia` dengan tombol `Yang baru` dan tombol pembaruan. `Bantuan › Periksa pembaruan...` menanyakannya kapan saja.

| Build | Cara memperbarui |
|---|---|
| Installer Windows | `Perbarui` mengunduh installer baru, menanyakan perubahan yang belum disimpan, menginstal, dan memulai ulang |
| Zip portabel Windows | Mulai 0.1.36, `Perbarui` mengunduh versi baru, bertanya soal perubahan yang belum disimpan, mengganti file program di foldernya, dan memulai ulang |
| macOS | `Perbarui` mengunduh versi baru, bertanya soal perubahan yang belum disimpan, mengganti aplikasinya, dan memulai ulang |
| AppImage Linux | `Perbarui` memperbarui file AppImage di tempat. Gear Lever dan AppImageUpdate bisa melakukan hal yang sama dari luar |
| `.tar.gz` Linux | `Unduh...` membuka halaman unduhan |
| Microsoft Store | Store yang memperbaruinya. Build ini tidak punya pemeriksaan pembaruan sendiri |

Untuk mematikan pemeriksaan itu, buka `Opsi › Pengaturan umum...` dan hapus centang `Periksa pembaruan secara otomatis`.

## File yang dibuka LYNX dari desktop

Klik dua kali sebuah file di file manager memulai LYNX SHARE dengan file itu, jika sistem tahu bahwa LYNX SHARE membuka jenis itu. Apa yang didaftarkan bergantung pada cara kamu menginstalnya.

| Sistem dan cara instal | Klik dua kali membuka di LYNX SHARE | Hanya tercantum di "Open with" |
|---|---|---|
| Installer Windows | `.lynx`, dan `.lynxpack` (paket sesi) | `.flp`, jika kamu membiarkan `Offer LYNX SHARE in "Open with" for FL Studio projects (.flp)` di installer tetap tercentang |
| Zip portabel Windows | `.lynx` dan `.lynxpack`, didaftarkan untuk penggunamu saat LYNX SHARE pertama kali dijalankan | tidak ada |
| Microsoft Store | `.lynx`, `.flp`, `.mid`, dan `.midi`, dideklarasikan oleh paketnya | tidak ada |
| macOS `.dmg` | `.lynx`, `.flp`, dan `.mid` dideklarasikan, jadi Finder menawarkan LYNX SHARE untuk file itu | |
| `.tar.gz` Linux dan entri menu AppImage | `.lynx` | |

Catatan:

- FL Studio tetap menjadi program bawaan untuk `.flp`. Untuk mengubahnya di Windows, pakai pilihan *Open with* di sistemmu.
- Jenis lain yang bisa dibuka LYNX SHARE (`.als`, `.flm`, `.dawproject`, `.band`, `.blx`, `.zip`, proyek `.mid`, dan modul tracker) dibuka dengan `File › Buka...` atau dengan menyeretnya ke jendela. LYNX SHARE tidak mendaftarkannya ke sistem. Jika kamu mengaturnya sendiri di sistemmu, LYNX SHARE membukanya saat dijalankan dengan file itu.
- Di Windows dan Linux, klik dua kali saat LYNX SHARE sudah berjalan memulai jendela LYNX SHARE lain dengan file itu. Di macOS file masuk ke jendela yang sudah terbuka. Lihat [Beberapa proyek sekaligus](/wiki/multi-window/).
- Di Linux, `install.sh` dari `.tar.gz` dan `LYNX --menu-entry on` (AppImage) mendaftarkan jenis `.lynx` dan entri menu. Flatpak yang kamu build sendiri memakai jenis yang sama.
- Klik dua kali pada sample atau proyek di dalam Browser adalah hal yang berbeda. Lihat [Browser](/wiki/browser/).

## Menghapus

- Installer Windows: copot LYNX SHARE dari daftar *Apps & features* di Windows.
- Zip portabel: hapus folder hasil ekstrak.
- `.tar.gz` Linux: jalankan `./install.sh --uninstall`.

## Perlu diketahui

- Build Windows tidak bertanda tangan sampai permohonan penandatanganan kode proyek ini diterima. Aplikasi macOS hanya punya tanda tangan ad-hoc. Paket Linux tidak ditandatangani.
- Untuk memeriksa unduhan, bandingkan SHA-256-nya dengan baris di `SHA256SUMS.txt` di halaman rilis.
- Installer, zip, `.dmg`, dan `.tar.gz` menyertakan proyek demo `Demo.lynx`.
- Menutup bilah pembaruan dengan tombol tutupnya melewati versi itu.

## Terkait

- [Mulai di sini](/wiki/getting-started/)
- [Pengaturan audio](/wiki/audio-setup/)
- [Pemecahan masalah](/wiki/troubleshooting/)
- [Unduh](/download/)
- [Pembaruan](/updates/)
- [Pembaruan, kanal, dan kembali ke versi lama](/wiki/updates/)
- [Privasi dan mode offline](/wiki/privacy-offline/)
