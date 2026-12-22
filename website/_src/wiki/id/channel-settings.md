---
source: 9984128a33
review: machine-translated, native review due in 0.1.36 (round 190yq)
---
Setiap channel di [Channel rack](/wiki/channel-rack/) punya jendela pengaturan. Strip di bagian atas berisi kontrol milik channel itu. Tab di sisi kiri strip memilih halaman: halaman instrumen, `Pengaturan envelope / instrumen` untuk Sampler dan synth, serta `Fungsi lain-lain`, halaman kunci pas. Setiap channel punya satu jendela. Judulnya adalah nama channel dengan insert Mixer-nya dalam tanda kurung.

## Cara membukanya

- Klik tombol nama channel di Channel rack. Klik lagi untuk menutup jendela.
- Klik kanan nama channel. Channel Sampler punya `Pengaturan sampler (pitch, envelope, balik)...`, synth punya `Pengaturan synth (osilator, envelope, filter)...`, dan channel lain yang punya jendela punya `Pengaturan channel...`.
- `Fungsi lain-lain (polifoni, grup cut, arpeggiator)...` di menu yang sama membuka jendela pada halaman `Fungsi lain-lain`. Berlaku untuk semua channel.
- Jatuhkan sebuah sample ke rack: jendela channel baru terbuka. Tahan `Alt` saat menjatuhkan agar tetap tertutup.

Channel dengan plugin yang di-host akan membuka jendela milik plugin itu sendiri. Untuk channel seperti itu, `Fungsi lain-lain...` membuka jendela yang hanya berisi halaman `Fungsi lain-lain`.

`Tampilan › Ratakan semua editor channel` (`Shift+F12`) memindahkan setiap jendela channel yang terbuka ke posisi jendela yang sedang fokus. Di layout Clip-launch dan Simple, item ini ada di `Tampilan › Jendela dan alat`.

## Strip header

| Bagian | Fungsinya |
|---|---|
| `NYALA` | Channel hidup atau mati (mute) |
| `PAN` | Pan channel |
| `VOL` | Volume channel |
| `PITCH` | Menyetel nada channel dalam rentang yang diatur RANGE. Nilainya tampil dalam sen |
| `RENTANG` | Berapa semitone knob PITCH dapat bergerak ke kedua arah, 0 sampai 48. Bawaannya 2 |
| `TRACK` | Insert Mixer tempat channel diputar. Seret atau pakai roda untuk memilih yang lain. Klik ganda menampilkan insert itu di [Mixer](/wiki/mixer/). Menu klik kanannya punya `Tetapkan ke track mixer kosong` |

Klik kanan sebuah knob untuk menu nilainya. PAN, VOL, dan PITCH bisa diotomatisasi. Arahkan mouse ke sebuah tab untuk melihat namanya.

## Bilah judul jendela

Saat jendela di-dock di jendela utama, bilah judulnya punya tombol tambahan:

| Bagian | Fungsinya |
|---|---|
| ▸ (`Menu plugin`) | Menu channel: `Piano roll`, `Ganti`, `Hapus...`, preset, `Ganti nama, warna, dan ikon...`, `Ubah warna...`, `Warna acak`, `Penskalaan`, dan `Terlepas`. Item yang tidak bisa dilakukan jendela ini berwarna abu-abu. Kolom `Channel`-nya punya `Simpan status channel sebagai...`, `Jelajahi status channel`, dan `Rutekan ke track mixer kosong` (`Ctrl+L`) |
| Gerigi (`Tampilkan / sembunyikan header`) | Menyembunyikan atau menampilkan strip header. Jendela tiap channel mengingat pilihannya |
| `-` (`Ciutkan ke bilah judul`) | Mengecilkan jendela menjadi bilah judulnya saja. Klik lagi untuk jendela penuh. Lain kali jendela terbuka dengan cara yang sama |
| Nama preset dan panah | Tampil untuk instrumen yang punya preset. Klik nama untuk daftarnya, atau pindah dengan panah |

Klik kanan bilah judul untuk mengganti nama channel. `Penskalaan` mengatur ukuran jendela: `Host` atau persentase. Ukurannya disimpan bersama proyek.

`Terlepas` menunjukkan apakah jendela mengambang sendiri, bukan di-dock. Ini diatur oleh `Lepaskan semua plugin baru` di [Settings](/wiki/settings/).

## Halaman-halaman

| Tab | Tampil untuk | Isinya |
|---|---|---|
| `Pengaturan sample` | Channel Sampler dan channel audio clip | Sample dan cara memutarnya (lihat di bawah) |
| `Editor plugin` | Instrumen bawaan lainnya | Pengaturan milik instrumen itu |
| `Pengaturan envelope / instrumen` | Sampler dan synth | Envelope filter dan pitch serta LFO |
| `Opsi plugin` | Fruity Slicer dan beberapa engine FL lain, menggantikan `Pengaturan envelope / instrumen` | Envelope dan LFO voice (Panning, Volume, Mod X, Mod Y, Pitch) beserta filternya |
| `Matriks modulasi` | Braid | Envelope, LFO, atau sumber MIDI mana yang menggerakkan knob Braid yang mana, dan seberapa besar |
| `Fungsi lain-lain` | Semua channel | Level, polifoni, waktu, tracking, cut group, arpeggiator, echo delay |

Jendela Sampler mempertahankan satu ukuran di semua tab-nya. Jendela lain mengikuti ukuran tab yang ditampilkan.

## Halaman Sample

| Bagian | Fungsinya |
|---|---|
| Baris `File` | Tombol Load (`Muat file sample... / Riwayat sample`), `Cari sample di browser`, dan `Hapus sample` |
| `Konten` | Opsi pemuatan FL, dipertahankan untuk proyek FL, dan `Mode declick` |
| `Pemutaran` | `Offset awal`, `Awal` dan `End` loop, `Gunakan titik loop`, dan `Loop ping-pong` |
| `Time stretching` | `Pitch`, `Kali`, `Waktu`, dan kotak `Mode`. Lihat [Mode stretch dan warp](/wiki/stretch-and-warp-modes/) |
| `Efek yang dihitung awal` | `Hapus DC offset`, `Normalisasi`, `Balik`, `Balik polaritas`, `Pudar stereo`, `Tukar stereo`, dan knob `Awal smp`, `Panjang`, `In`, `Out`, `Crossfade`, dan `Pangkas` |
| Waveform | Klik untuk mendengarkan sample. Roda untuk zoom. Seret marker awal dan garis loop. Klik kanan untuk menunya, dengan `Muat ulang`, `Simpan sebagai...`, `Cari lokasi file`, dan `Edit di editor audio` |

Menjatuhkan sample dari [Browser](/wiki/browser/) ke waveform akan mengganti sample channel.

### Ekstra LYNX

Di bawah waveform, grup `Ekstra LYNX` berisi kontrol Sampler yang tidak punya tempat di halaman FL Studio: `Gain`, `Attack`, `Decay`, `Sustain`, `Release`, `Cutoff`, `Resonansi`, tipe filter (`Low-pass`, `Band-pass`, `High-pass`, `Notch`), `Potong diri` (not baru memotong not sebelumnya, cocok untuk hi-hat dan 808), `Porta`, dan `Modulasi (envelope dan LFO)...`.

Channel audio clip tidak punya grup `Pemutaran` maupun LYNX extras, karena clip Playlist memutar seluruh sample-nya.

## Halaman Misc

| Bagian | Isinya |
|---|---|
| `Penyesuaian level` | Offset di atas nilai header: `Pan`, `Vol`, `Mod X`, `Mod Y` |
| `Polifoni` | `Maks` (jumlah not terbanyak sekaligus), `Slide` (waktu glide), `Porta`, dan `Mono` |
| `Waktu` | `Gate` (not panjang dipotong sampai panjang ini), `Shift` (menunda not, hingga satu step), `Swing`, dan `Porta penuh` |
| `Tracking` | `Vol` atau `Kunci nada`, lalu `Pan`, `Mod X`, `Mod Y`, dan `Tengah`: bagaimana velocity atau tuts not menggerakkan semua ini |
| `Grup` | Dua kotak angka, `Potong` (grup yang dipotong channel ini) dan `Oleh` (grup yang memotong channel ini), serta `Potong diri`. Sebuah not dari channel ini menghentikan channel yang kotak `Oleh`-nya berisi grup dari kotak `Potong` channel ini. `Potong diri` adalah sakelar yang sama dengan `Potong diri` di halaman Sample |
| `Arpeggiator` | Enam tombol arah di judul bagian (`Mati`, `Up`, `Down`, `Naik dan turun`, `Naik dan turun (lengket)`, `Acak`), knob `Waktu` (waktu step) dan `Gate`, kotak angka `Rentang` dan `Ulang`, `Slide`, dan daftar `Chord` |
| `Echo delay / mode fat` | `Feed`, `Pan`, `Mod X`, `Mod Y`, `Pitch`, `Waktu`, `Echo`, `Ping pong`, dan `Mode fat` |
| `Nada dasar` | `Reset` (ke C5), `Aktifkan main pitch`, `Tambah ke kunci`, slider `Setel halus` (dari tengah), dan keyboard untuk memilih nada dasar |

## Terkait

- [Channel rack](/wiki/channel-rack/)
- [Mode stretch dan warp](/wiki/stretch-and-warp-modes/)
- [Audio editor](/wiki/audio-editor/)
- [Mixer](/wiki/mixer/)
