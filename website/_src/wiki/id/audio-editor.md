---
source: 70af28b5b5
review: machine-translated, native review due in 0.1.36 (round 190yq)
---
Audio editor menampilkan satu potongan audio sebagai waveform atau spektrogram. Fiturnya mengikuti Edison di FL Studio. Anda memilih sebagian, mengeditnya, lalu mengirim hasilnya ke [Playlist](/wiki/playlist/) atau ke channel Sampler. Hasil edit tetap berada di editor sampai Anda mengirim atau menyimpannya.

## Cara membukanya

| Dari mana | Yang terbuka |
|---|---|
| `Tampilan › Editor audio` | Sample channel Sampler yang dipilih, atau editor kosong bila tidak ada channel sample yang dipilih. Tidak ada tombol bawaan; atur di manajer [Pintasan](/wiki/shortcuts/) (`Buka editor audio`) |
| `Edit › Editor audio...` | Editor kosong, untuk merekam atau membuka file |
| Channel rack, klik kanan nama channel Sampler › `Edit sample di editor audio...` | Sample channel itu |
| Halaman Sampler, klik kanan waveform › `Edit di editor audio` | Sample channel itu. Lihat [Channel settings](/wiki/channel-settings/) |
| Playlist, menu sebuah audio clip › `Edit sample` | Sample clip itu |
| Browser, menu sebuah sample › `Edit di editor audio...` | File itu |
| Mixer, menu sebuah insert › `Editor audio (rekam insert ini)...` | Editor yang siap merekam insert itu |
| Menu tombol rekam › `Rekam ke editor audio...` | Editor kosong |

Di layout Clip-launch, tombol `Edit` di Clip View sebuah audio clip membuka sample di jendela editor.

## Seleksi

1. Seret di atas waveform untuk memilih sebagian.
2. `Shift`+klik memindahkan tepi seleksi yang lebih dekat ke posisi klik.
3. `Ctrl`+klik menaruh kursor tanpa membuat seleksi.
4. Klik ganda memilih region di bawah mouse. Bila tidak ada region di sana, yang dipilih adalah bagian di antara marker di sekitarnya, atau seluruhnya.
5. `Ctrl+A` memilih semuanya. `Esc` menghapus seleksi.

Alat bekerja pada seleksi, atau pada seluruh audio bila tidak ada yang dipilih. `Potong`, `Delete`, `Pangkas`, dan `Senyapkan` membutuhkan seleksi.

Roda memperbesar tampilan di sekitar mouse dan `Shift`+roda menggulir. `Tampilan › Roda menggulir (LYNX)` menukarnya: roda menggulir dan `Ctrl`+roda memperbesar.

## Menu Edit

Tombol menu editor memiliki `File`, `Format`, `Edit`, `Pilih`, `Alat`, `Region`, `Tampilan`, `Snap`, dan `Rekam`. Klik kanan waveform untuk sebagian besar item Edit.

| Item | Fungsinya |
|---|---|
| `Potong`, `Salin` | Memotong atau menyalin seleksi |
| `Tempel sisipkan` | Menyisipkan isi clipboard di kursor |
| `Tempel ganti` | Mengganti seleksi dengan isi clipboard |
| `Tempel campur` | Mencampur isi clipboard ke dalam audio |
| `Tempel stretch` | Menyesuaikan isi clipboard dengan panjang seleksi |
| `Delete` | Menghapus seleksi |
| `Bersihkan (senyap)` | Membuat seleksi menjadi hening |
| `Pangkas (pertahankan pilihan)` | Hanya menyimpan seleksi (`Ctrl+Del`, seperti di Edison) |
| `Sisipkan senyap...` | Menambahkan keheningan di kursor (`Ins`, seperti di Edison) |
| `Edit tanpa klik (halus)` | Memotong, menghapus, memangkas, menempel, dan membuat hening tanpa bunyi klik di tepinya |

Menu ini juga punya `Tempel mix (envelope)`, `Tempel mix (spektral)...`, `Tempel ganti (drum)`, `Kirim pilihan ke channel Sampler baru`, dan `Hapus bagian setelah loop`.

## Alat dan toolbar

Menu `Alat` dikelompokkan menjadi `Envelope`, `Amp`, `Bentuk gelombang`, `Waktu`, `Channel`, `Sintesis`, `Skrip`, `Noise gating`, `Spektral`, `Region`, dan `Analisis`. Isinya antara lain `Amp...`, `Normalisasi`, `Fade in`, `Fade out`, `Kurva fade`, `Balik`, `Time stretch / pitch shift...`, `Resample...`, `Bersihkan (denoise)...`, `Ekualisasi...`, `Reverb konvolusi...`, dan `Konversi ke MIDI`.

Toolbar punya tombol untuk edit yang umum: `Potong`, `Salin`, `Tempel`, `Delete`, `Pangkas`, `Senyapkan`, `Fade in`, `Fade out`, kurva fade, `Normalisasi`, `Amp...`, `Balik`, `Inversi`, `Tengah`, `Stretch...`, `Resample...`, `Marker`, `Region`, dan `Atur loop`.

Alat yang punya pengaturan membuka jendelanya sendiri dengan `Reset`, `Pratinjau`, `Terima`, dan `Batal`. `Terima` menjadi satu langkah undo.

## Undo

Editor punya daftar undo sendiri, terpisah dari milik proyek. `Ctrl+Z` mengurungkan dan `Ctrl+Y` mengulangi langkah editor. Tombol `Riwayat urungkan` menampilkan daftarnya.

Saat Anda menutup editor yang punya hasil edit yang belum dikirim, editor bertanya dulu: `Kirim ke channel` (atau `Simpan sebagai...`), `Buang`, atau `Batal`.

## Mengirim hasilnya

Tombol `Kirim` berisi:

| Item | Fungsinya |
|---|---|
| `Kirim ke Playlist sebagai clip audio` | Menaruh audio di Playlist |
| `Kirim ke channel terpilih` | Memberikan audio ke channel Sampler yang dipilih |
| `Kirim ke channel Sampler baru` | Membuat channel baru berisi audio |
| `Kirim pilihan ke channel Sampler baru` | Sama, tetapi hanya seleksinya |
| `Replace the sample of "..."` | Mengembalikan audio ke channel asalnya |

`File › Simpan sebagai WAV` menyimpannya sebagai file 16-bit, 24-bit, atau 32-bit float. Tombol seret menyeret seleksi, atau seluruh audio, ke Playlist atau Channel rack.

## Menjatuhkan file

Jatuhkan file audio dari [Browser](/wiki/browser/) atau sistem Anda ke editor. Selama Anda menahannya di atas waveform, waveform diberi garis tepi dan menyebutkan apa yang dilakukan penjatuhan itu.

- Editor kosong membuka file tersebut.
- Di atas audio, file menggantikannya. Ini satu langkah undo, jadi `Ctrl+Z` mengembalikan audio lama.
- Tahan `Ctrl` saat menjatuhkan untuk menyisipkan file di kursor.

## Tombol

Berlaku saat editor sedang fokus.

| Tombol | Fungsinya |
|---|---|
| `Space` | Putar atau hentikan |
| `R` | Rekam |
| `Del` | Hapus seleksi |
| `Ctrl+Del` | Trim: hanya simpan seleksi |
| `Ins` | Sisipkan keheningan di kursor |
| `Ctrl+X` / `Ctrl+C` / `Ctrl+V` | Potong, salin, tempel |
| `Ctrl+Z` / `Ctrl+Y` | Urungkan, ulangi |
| `Ctrl+S` | Simpan sebagai WAV |
| `Home` / `End` | Kursor ke awal atau akhir |
| `M` | Tambah marker di kursor |
| `L` | Loop pemutaran |
| `S` | Waveform atau spektrogram |
| `E` | Yang diedit mouse: waveform atau sebuah envelope |
| `C` | Edit bebas-klik hidup atau mati |
| `F` | Zoom out penuh |
| `+` / `-` | Perbesar atau perkecil |
| `1` sampai `5` | Mode snap |
| `F2` | Properti sample |

## Terkait

- [Recording](/wiki/recording/)
- [Channel settings](/wiki/channel-settings/)
- [Playlist](/wiki/playlist/)
- [Undo history](/wiki/undo-history/)
