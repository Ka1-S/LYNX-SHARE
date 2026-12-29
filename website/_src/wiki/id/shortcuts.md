---
source: 3ad8dcecb3
---
![Jendela Kelola pintasan: daftar aksi yang bisa dicari beserta tombol masing-masing](/assets/img/wiki/shortcuts.webp)

Ini adalah tombol bawaan di 0.1.33 alpha. `Bantuan › Pintasan` (`F1`) menampilkan daftar pintasan di dalam aplikasi. `Opsi › Kelola pintasan...` membuka editor pada gambar, tempat Anda mengubahnya.

> Di macOS aplikasi menampilkan tombol dengan nama Mac: Ctrl ditampilkan sebagai ⌘ dan Alt sebagai ⌥, baik di menu, petunjuk, tooltip, maupun kotak pencarian. Teks yang menyebut sebuah pintasan menampilkan tombol yang Anda atur sendiri.

## Mengubah pintasan

1. Pilih `Opsi › Kelola pintasan...`.
2. Ketik aksi atau tombol, misalnya `Ctrl+L`, di kotak pencarian. Daftar di sebelahnya membatasi pencarian ke satu tempat, dan `Hanya yang diubah` menampilkan yang sudah Anda ubah.
3. Klik aksinya.
4. Klik `Ubah` untuk mengganti tombolnya, atau `Tambah pintasan` untuk memberinya yang kedua, lalu tekan tombol barunya. `Esc` membatalkan.
5. Jika tombol itu sudah dipakai di tempat yang sama, sebuah pesan menyebutkan aksi lainnya dan memungkinkan Anda memindahkannya.

`Hapus` menghapus tombol sebuah aksi. `Reset ke bawaan` memulihkan satu aksi dan `Reset semua...` memulihkan semuanya. Perubahan Anda disimpan di `keys.json` di folder pengaturan (`%APPDATA%\LYNX` di Windows, `~/Library/Application Support/LYNX` di macOS, `~/.config/LYNX` di Linux). `Buka keys.json` membuka file itu.

## Tombol yang dipegang sistem Anda

LYNX SHARE menyerahkan tombol macOS, GNOME, dan KDE Plasma kepada sistem. Jika sistem memakai salah satu tombol FL Studio, aksinya mendapat tombol lain, yaitu tombol FL Studio for Mac jika ia memiliki sendiri. Windows mempertahankan setiap tombol FL Studio. Tombol yang Anda atur sendiri tetap milik Anda, dan `Kelola pintasan` memperingatkan sebelum Anda memberi sebuah aksi tombol yang dipegang sistem.

| Sistem | Yang berubah |
|---|---|
| macOS | Kuantisasi cepat `⌥⌘Q` (Piano roll dan Playlist), Hentikan suara `⇧⌘H`, Putar atau jeda `⇧⌘Space`, Riwayat urungkan `⌥⇧⌘H`, Ekspor › Master `⌥⇧⌘M`. Metronom dan Impor MIDI di Piano roll tidak memiliki tombol. `⌘Q`, `⌘H`, `⌘M`, `⌘W`, `⌘Space`, dan `⌃⌘F` melakukan apa yang dilakukan macOS |
| GNOME | Browser `Shift+Alt+F8`, Keyboard sentuh `Shift+Alt+F7`. Tangkap MIDI tidak memiliki tombol |
| KDE Plasma | `Ctrl+Shift+F4` (pattern kosong berikutnya, tanpa memberi nama), `Ctrl+Shift+F12` (menutup semua jendela kecuali yang sedang fokus), dan `Ctrl+Shift+Alt+L` (tampilan detail) menggantikan `Ctrl+F4`, `Ctrl+F12`, dan `Ctrl+Alt+L` |

## Transport dan rekaman

| Tombol | Fungsinya |
|---|---|
| `Space` | Putar, atau berhenti dan kembali ke tempat pemutaran dimulai |
| `Ctrl+Space` | Putar atau jeda |
| `Shift+Space` | Putar, atau berhenti di awal song atau pattern |
| `L`, `Ctrl+L` | Berpindah antara mode Pattern dan mode Song (Ctrl+L seperti di FL Studio; Channel Rack, Piano Roll, dan Mixer memakai Ctrl+L untuk perintah mereka sendiri) |
| `R` | Rekaman aktif atau mati |
| `Shift+R` | Rekam audio sekarang: mengaktifkan insert terpilih dan merekam |
| `Ctrl+M` | Metronom aktif atau mati |
| `Ctrl+P` | Hitungan awal sebelum merekam aktif atau mati |
| `Ctrl+I` | Rekaman menunggu not pertama, aktif atau mati |
| `Ctrl+B` | Blend not yang direkam aktif atau mati |
| `Ctrl+E` | Input per langkah aktif atau mati |
| `Numpad *` / `Numpad /` | Input per langkah: lompati satu step (jeda, atau not yang ditahan lebih lama) / mundur satu step |
| `Ctrl+H` | Hentikan suara (matikan semua not) |
| `Ctrl+T` | Keyboard ketik menjadi piano, aktif atau mati |
| `Alt+Numpad *` / `Alt+Numpad /` | Lompat ke marker song berikutnya atau sebelumnya |

Beberapa tombol ini melakukan hal lain di dalam editor yang sedang fokus. Di Piano Roll, `Ctrl+M` mengimpor file MIDI dan `Ctrl+B` menduplikasi. Di Playlist, `Ctrl+P` adalah mode Performance.

## File dan penyuntingan

| Tombol | Fungsinya |
|---|---|
| `Ctrl+N` | Simpan versi baru di tata letak Pattern (seperti di FL Studio); Proyek baru di tata letak peluncuran klip dan sederhana |
| `Ctrl+O` | Buka proyek |
| `Ctrl+S` | Simpan |
| `Ctrl+Shift+S` | Simpan sebagai |
| `Ctrl+Alt+S` | Simpan versi baru (setiap tata letak) |
| `Ctrl+R` | Ekspor audio |
| `Ctrl+Shift+R` | Ekspor file MP3 |
| `Ctrl+Shift+M` | Ekspor file MIDI |
| `Ctrl+Z` | Urungkan. Ditekan lagi, ia mengulangi langkah itu |
| `Ctrl+Alt+Z` | Urungkan mundur, langkah demi langkah |
| `Ctrl+Y` atau `Ctrl+Shift+Z` | Ulangi |
| `Ctrl+Alt+H` | Riwayat urungkan |
| `Ctrl+F` | Cari di Browser |
| `Alt+F4` | Keluar, setelah menawarkan untuk menyimpan perubahan (Close FL Studio di FL Studio). Di jendela plugin atau alat, ia menutup jendela itu |

## Jendela

| Tombol | Fungsinya |
|---|---|
| `F5` | Playlist |
| `F6` | Channel Rack |
| `F7` | Piano Roll |
| `F9` | Mixer |
| `Alt+F8` | Browser |
| `F8` | Pemilih plugin |
| `Shift+F8` | Database plugin (di Browser) |
| `Enter` | Maksimalkan atau pulihkan Playlist |
| `F10` | Pengaturan MIDI |
| `F11` | Info proyek |
| `F12` | Tutup semua jendela (plugin, pengaturan channel, alat) |
| `Alt+F12` | Tutup semua jendela plugin |
| `Ctrl+F12` | Tutup semua jendela kecuali yang sedang fokus |
| `Alt+F7` | Keyboard sentuh |
| `Ctrl+F5` | Tempo tapper |
| `F1` | Daftar pintasan |
| `Shift+F1` | Tahan untuk membaca petunjuk lengkap kontrol di bawah mouse. Melepasnya tidak mengubah apa pun |

## Tampilan Clip dan tampilan Device

Tombol-tombol ini hanya berfungsi di alur kerja Peluncuran klip.

| Tombol | Fungsinya |
|---|---|
| `Ctrl+Alt+L` | Menampilkan atau menyembunyikan tampilan detail |
| `Ctrl+Alt+3` | Tampilan Clip |
| `Ctrl+Alt+4` | Tampilan Device |
| `Shift+Tab` | Beralih antara tampilan Clip dan tampilan Device |
| `Left` / `Right` | Tampilan Device: memilih perangkat sebelumnya, berikutnya |
| `Del` atau `Backspace` | Tampilan Device: menghapus efek terpilih |

## Pattern

| Tombol | Fungsinya |
|---|---|
| `Numpad +` / `Numpad -` | Pattern berikutnya, sebelumnya |
| `Numpad 1` sampai `Numpad 9` | Pilih pattern 1 sampai 9 |
| `F4` | Pattern kosong berikutnya, dan beri nama |
| `Ctrl+F4` | Pattern kosong berikutnya, tanpa memberi nama |
| `Shift+F4` | Pattern kosong pertama, dan beri nama |
| `F2` | Ganti nama dan warna pattern |
| `Ctrl+Shift+C` | Kloning pattern |
| `Ctrl+Shift+Ins` | Sisipkan pattern kosong sebelum pattern saat ini |
| `Ctrl+Shift+Del` | Hapus pattern |
| `Ctrl+Shift+Up` / `Ctrl+Shift+Down` | Pindahkan pattern ke atas, ke bawah |

## Channel Rack

| Tombol | Fungsinya |
|---|---|
| `Up` / `Down` | Pilih channel di atas, di bawah |
| `Shift+Up` / `Shift+Down` | Perluas pilihan |
| `Alt+Up` / `Alt+Down` | Pindahkan channel terpilih |
| `Ctrl+A` | Pilih semua channel |
| `Ctrl+X` / `Ctrl+C` / `Ctrl+V` | Potong, salin, tempel step milik channel terpilih |
| `Ctrl+Shift+Left` / `Ctrl+Shift+Right` | Putar step ke kiri, ke kanan |
| `Alt+C` | Kloning channel terpilih |
| `Alt+Del` | Hapus channel terpilih |
| `Alt+G` | Kelompokkan channel terpilih |
| `Ctrl+L` | Rutekan ke trek mixer kosong (channel terpilih mendapat insert Mixer yang kosong) |
| `Ctrl+K` | Jalur grafik step aktif atau mati |
| `1` sampai `0` | Mute atau batalkan mute channel 1 sampai 10 |
| `Ctrl+1` sampai `Ctrl+0` | Solo channel 1 sampai 10 |

## Piano Roll

| Tombol | Fungsinya |
|---|---|
| `P` `B` `N` `D` `T` `C` `E` `Z` `Y` | Pensil, Kuas, Kuas drum, Penghapus, Mute, Pisau, Laso, Zoom, Dengarkan |
| `S` | Not slide aktif atau mati (untuk not baru) |
| `G` / `K` | Channel sebelumnya, berikutnya |
| `H` / `J` | Channel sebelumnya, berikutnya yang memiliki not |
| `Ctrl+A` | Pilih semua |
| `Ctrl+D` atau `Esc` | Batalkan pilihan |
| `Ctrl+C` / `Ctrl+X` / `Ctrl+V` | Salin, potong, tempel |
| `Ctrl+B` | Duplikat |
| `Del` | Hapus pilihan |
| `Shift+Up` / `Shift+Down` | Geser pilihan satu semitone |
| `Ctrl+Up` / `Ctrl+Down` | Geser pilihan satu oktaf |
| `Shift+Left` / `Shift+Right` | Geser pilihan satu langkah grid |
| `Up` / `Down` / `Left` / `Right` | Gulir tampilan. Dengan ekstra LYNX `Tombol panah memindahkan pilihan tanpa Shift (LYNX)`, dan di tata letak peluncuran klip dan sederhana, tombol ini menggeser pilihan |
| `Ctrl+Shift+Left` / `Ctrl+Shift+Right` | Putar not dalam bar |
| `Backspace` | Snap mati atau aktif |
| `Ctrl+Q` | Kuantisasi cepat (awal dan panjang). `⌥⌘Q` di macOS |
| `Shift+Q` | Kuantisasi awal |
| `Ctrl+U` | Cacah ke grid |
| `Ctrl+G` | Gabungkan not yang bersentuhan |
| `Ctrl+L` | Legato |
| `Shift+D` | Buang panjang: not kehilangan panjangnya (not langkah FL, digambar sebagai pil) |
| `Ctrl+P` | Porta aktif atau mati untuk pilihan |
| `Alt+M` / `Shift+Alt+M` | Mute, batalkan mute pilihan |
| `Alt+V` | Ghost note aktif atau mati |
| `Shift+I` | Balik pilihan |
| `Shift+G` / `Alt+G` | Kelompokkan, bubarkan kelompok not terpilih |
| `Alt+C` | Warnai not terpilih dengan warna not |
| `Shift+C` | Pilih not dengan warna yang sama |
| `Shift+N` | Stempel chord: tidak ada (not tunggal) |
| `Ctrl+Ins` / `Ctrl+Del` | Sisipkan, hapus ruang (pilihan waktu) |
| `Ctrl+M` | Impor file MIDI |
| `Ctrl+Shift+M` | Ekspor sebagai file MIDI |
| `PageUp` / `PageDown` | Perbesar, perkecil |
| `Shift+1` / `Shift+2` / `Shift+3` | Zoom ke 1, 4, 16 bar |
| `Shift+4` | Zoom untuk menampilkan semuanya |
| `Shift+5` | Zoom ke pilihan |
| `Shift+0` | Pusatkan tampilan pada playhead |

### Alat not

Setiap tombol membuka dialog satu alat not di Piano Roll.

| Tombol | Fungsinya |
|---|---|
| `Alt+A` | Arpeggio |
| `Alt+S` | Strum |
| `Alt+Y` | Balik |
| `Alt+R` | Acak |
| `Alt+X` | Skala level |
| `Alt+K` | Batasi ke rentang |
| `Alt+Q` | Kuantisasi |
| `Alt+U` | Cacah |
| `Alt+F` | Flam |
| `Alt+W` | Claw machine |
| `Alt+O` | LFO |
| `Alt+L` | Artikulasi |
| `Alt+E` | Riff machine |
| `Alt+P` | Buat progresi chord |
| `Ctrl+Alt+Y` | Menjalankan skrip terakhir lagi |

## Playlist

| Tombol | Fungsinya |
|---|---|
| `P` `B` `D` `T` `C` `E` `Z` `Y` `S` | Pensil, Kuas, Penghapus, Mute, Pisau, Laso, Zoom, Dengarkan, Slip |
| `Ctrl+A` | Pilih semua |
| `Ctrl+C` / `Ctrl+X` / `Ctrl+V` | Salin, potong, tempel |
| `Ctrl+B` | Duplikat |
| `Del` | Hapus clip terpilih |
| `Shift+Del` | Hapus clip terpilih dan tutup celahnya |
| `Shift+Left` / `Shift+Right` | Memindahkan clip terpilih satu langkah snap ke kiri, kanan |
| `Shift+Up` / `Shift+Down` | Memindahkan clip terpilih satu track ke atas, bawah |
| `Up` / `Down` | Menggulir tampilan satu track ke atas, bawah |
| `Alt+Up` / `Alt+Down` | Memindahkan track terpilih ke atas, bawah (menggulir tampilan jika tidak ada track terpilih) |
| `Alt+Left` / `Alt+Right` | Menggeser clip terpilih ke kiri, kanan dengan langkah halus, tanpa snap. `Shift+Alt` melakukan hal yang sama |
| `Ctrl+D` | Membatalkan pilihan clip dan waktu |
| `Shift+I` | Membalik pilihan |
| `Shift+C` | Memilih clip dari sumber terpilih |
| `Shift+S` | Ripple editing aktif atau mati |
| `Backspace` | Snap mati atau aktif |
| `Alt+M` / `Shift+Alt+M` | Mute, batalkan mute clip terpilih |
| `Shift+M` | Stretch audio saat mengubah ukuran clip audio, aktif atau mati |
| `Ctrl+Shift+V` | Jadikan clip terpilih unik |
| `Ctrl+G` | Gabungkan klip pattern |
| `Ctrl+Shift+G` | Gabungkan klip pattern yang mirip |
| `Ctrl+Alt+G` | Gabungkan klip otomasi |
| `Ctrl+Shift+B` | Kloning track Playlist terpilih |
| `Ctrl+Q` | Kuantisasi awal clip. `⌥⌘Q` di macOS |
| `7` / `8` | Turunkan, naikkan pitch clip audio terpilih satu semitone |
| `9` | Balik clip audio terpilih |
| `Ctrl+Ins` / `Ctrl+Del` | Sisipkan, hapus sepanjang pilihan waktu di semua track |
| `Ctrl+Alt+Ins` | Memotong clip dan menyisipkan ruang |
| `Ins` | Memotong clip di bawah mouse pada garis grid terdekat |
| `Ctrl+Alt+Home` | Mengubah ukuran clip dari kiri, nyala atau mati |
| `Ctrl+Left` / `Ctrl+Right` | Pilih waktu sebelumnya, berikutnya |
| `Ctrl+Enter` | Pilih waktu di sekitar pilihan |
| `Alt+T` | Tambah marker waktu |
| `Ctrl+T` | Tambah marker otomatis |
| `Shift+Alt+T` | Tambah perubahan birama |
| `Shift+T` | Tempatkan marker loop |
| `Ctrl+Alt+C` | Konsolidasi pilihan Playlist |
| `Ctrl+P` | Mode performance aktif atau mati |
| `PageUp` / `PageDown` | Perbesar, perkecil |
| `Shift+1` / `Shift+2` / `Shift+3` | Zoom ke 1, 4, 16 bar |
| `Shift+4` | Zoom untuk menampilkan semuanya |
| `Shift+5` | Zoom ke pilihan |
| `Shift+0` | Pusatkan tampilan pada playhead |

## Mixer

| Tombol | Fungsinya |
|---|---|
| `Alt+Left` / `Alt+Right` | Pindahkan insert terpilih ke kiri, ke kanan |
| `F2` | Ganti nama dan warna insert terpilih |
| `S` | Solo insert terpilih |
| `Alt+S` | Solo insert terpilih beserta insert yang mengumpannya |
| `Ctrl+L` | Rutekan channel terpilih ke track ini (insert terpilih) |
| `Ctrl+Shift+L` | Rutekan channel terpilih mulai dari track ini (insert terpilih) |
| `Alt+L` | Pilih channel yang tertaut ke insert terpilih |
| `Del` | Menghapus insert terpilih. LYNX SHARE bertanya dulu |
| `Ctrl+E` | Buka editor audio |
| `Shift+E` | Buka editor audio dan rekam |
| `Ctrl+Shift+S` | Simpan status insert terpilih sebagai... (status trek Mixer; di luar Mixer ini Simpan sebagai) |
| `Alt+R` | Render insert yang diaktifkan ke file wave |
| `Shift+Alt+R` | Render insert terpilih ke file wave |

## Browser

| Tombol | Fungsinya |
|---|---|
| `Up` / `Down` | File sebelumnya, berikutnya (dengan pratinjau) |
| `Shift+Up` / `Shift+Down` | File sebelumnya, berikutnya ke channel terpilih |
| `Enter` | Muat file ke channel terpilih |
| `Left` | Tutup folder, atau naik ke folder induk |
| `Right` | Buka folder |
| `F2` / `Shift+F3` | Hasil pencarian sebelumnya |
| `F3` | Hasil pencarian berikutnya |
| `Ctrl+Up` | Tutup semua folder |

## Perlu diketahui

- Selagi piano keyboard ketik aktif, tombolnya memainkan not dan sebagian besar pintasan satu huruf dijeda (`L` tetap bekerja). Matikan dengan `Ctrl+T`.
- Sebuah pintasan bekerja di mana saja atau di satu jendela. Pintasan milik sebuah jendela menang atas tombol yang sama yang berlaku di mana saja, selagi jendela itu fokus.
- Beberapa aksi tidak memiliki tombol default, misalnya Palet tambah cepat. Beri tombol di editor.
- Di Playlist, tombol yang memindahkan clip memindahkan semua clip jika tidak ada yang dipilih. Langkah halus `Alt+Left` dan `Alt+Right` adalah satu piksel pada zoom saat ini.
- Pintasan LYNX SHARE juga berfungsi saat jendela plugin sedang fokus, misalnya `Space`. Huruf dan angka biasa lebih dulu masuk ke plugin, dan `Esc` menutup jendelanya.

## Terkait

- [Tur jendela](/wiki/tour/)
- [Pengaturan](/wiki/settings/)
- [Controller MIDI](/wiki/midi-controllers/)
- [Pindahan dari FL Studio](/wiki/coming-from-fl-studio/)
