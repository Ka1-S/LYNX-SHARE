---
source: fbeb7f84ed
---
![Alur kerja peluncuran klip: kisi clip dan scene di kiri, Picker dan Playlist di kanan](/assets/img/cliplaunch.webp)

Ganti lewat tombol tata letak di samping menu, atau lewat `Tampilan › Tata letak`, baris pertama menu Tampilan, yang menunjukkan tata letak yang sedang dipakai (misalnya `Tata letak: Pattern`). Keduanya berisi `Pattern (FL Studio)`, `Peluncuran clip (Ableton Live)`, dan `Sederhana (BandLab)`. Pilihan yang sama ada di `Opsi › Pengaturan umum`, di bawah Workflow. Pilihan itu tersimpan saat kamu menutup program. Saat LYNX SHARE pertama kali dijalankan, sebuah kartu sambutan menanyakan dari mana kamu datang dan memilih tata letak yang cocok.

Alur kerja Pattern, yang menjadi bawaan, bekerja seperti FL Studio: Channel Rack, pattern, Piano Roll, Playlist, dan Mixer. Alur kerja peluncuran klip, bergaya Ableton Live, menambahkan kisi clip dengan scene di samping Playlist, mixer Session, serta tampilan clip dan perangkat; pattern dan Channel Rack tetap tersedia. Alur kerja sederhana memadukan gaya satu jendela BandLab yang mudah dengan cara kerja FL Studio Mobile: track dan timeline, loop, pad, dan perekaman cepat. Beralih hanya memindahkan jendela: proyeknya tetap sama.

## Meluncurkan clip di kisi

1. Pilih `Tampilan › Tata letak › Peluncuran clip (Ableton Live)`. Kisi clip muncul di samping Playlist.
2. Klik kanan slot kosong, pilih `Taruh pattern di sini`, lalu pilih sebuah pattern. Klik dua kali slot kosong menaruh pattern saat ini di sana.
3. Klik segitiga di kiri clip untuk meluncurkannya. Kalau transport berhenti, transport dimulai.
4. Klik segitiga sebuah scene, di kolom `Scene`, untuk meluncurkan setiap clip di baris itu.
5. Klik `Hentikan semua clip` untuk menghentikan semuanya.
6. Klik `Kembali ke Playlist` supaya track memutar clip Playlist-nya lagi.

## Yang berubah di layar

- Kisi clip ditampilkan di samping Playlist. Track Playlist menjadi kolom dan scene menjadi baris.
- Bilah judul Playlist mendapat sakelar `Keduanya`, `Grid`, `Song`. `Grid` hanya menampilkan kisi, `Song` hanya Playlist.
- Pada pertama kali, Channel Rack disembunyikan. `F6` atau tombolnya di toolbar menampilkannya.
- Jalur otomasi Playlist dinyalakan.
- Tata letak jendela disimpan per gaya, jadi setiap gaya kembali seperti yang kamu tinggalkan.
- Di bawah grid, tombol `Mixer` menampilkan atau menyembunyikan mixer Session, seperti di Ableton Live: `Masuk/Keluar` (`Audio dari`, `Monitor`, `Audio ke`), `Send`, `Tunda track`, dan volume tiap track beserta activator, solo, tombol arm, dan meter-nya, ditambah strip `Utama`.
- `Groove`, di bawah grid, menampilkan Groove Pool. `Terapkan groove ke not` menulis groove ke dalam not clip MIDI.
- Tombol `MIDI` dan `Kunci nada` memulai MIDI Map Mode dan Key Map Mode. Lihat [Kontroler MIDI](/wiki/midi-controllers/).

## Kisi

Clip yang diluncurkan tidak langsung mulai. Clip menunggu titik kuantisasi peluncuran berikutnya, dan segitiganya berkedip sampai saat itu. Kotak di bagian bawah kisi mengatur kuantisasi peluncuran global, yang dipakai setiap clip yang diatur ke `Global`. Penghentian menunggu dengan cara yang sama.

Klik kanan sebuah clip untuk melihat pengaturannya.

| Pengaturan | Fungsinya |
|---|---|
| `Kuantisasi peluncuran` | Kapan clip ini mulai: `Global`, `Tidak ada`, `8 bar` sampai `1/32` |
| `Mode peluncuran` | `Pemicu`, `Gate`, `Alih`, atau `Ulang` |
| `Legato (pertahankan posisi)` | Clip mengambil alih posisi putar dari clip yang sebelumnya diputar di track itu |
| `Loop` | Aktif: clip berulang. Mati: diputar sekali, lalu track berhenti |
| `Aksi lanjutan` | Yang terjadi setelah clip: dua aksi dengan peluang masing-masing, dan waktu sampai keduanya dijalankan |
| `Buat rantai aksi lanjutan` | Dengan beberapa clip terpilih: setiap clip diputar sekali lalu lanjut ke berikutnya, dan yang terakhir melompat kembali ke yang pertama, seperti di Ableton Live |
| `Delete` | Mengosongkan slot |

Klik kanan slot kosong untuk `Tombol berhenti (adegan menghentikan track ini di sini)`. Mengklik kotak di kiri slot kosong menghentikan track itu. Klik kanan sebuah scene untuk `Sisipkan adegan`, `Tambah adegan di bawah`, `Hapus adegan`, `Ganti nama adegan...`, dan tempo scene.

Clip bisa dipotong, disalin, ditempel, dan diduplikasi (`Ctrl+D`) dari menunya, dan diseret antar slot serta ke atau dari Playlist. Pattern atau sample yang diseret dari Browser, atau file audio yang dijatuhkan dari luar, mengisi slot tempat mereka mendarat, dan audio yang dijatuhkan diwarp ke tempo proyek. Menu sebuah scene juga punya `Duplikat` dan `Tangkap dan sisipkan adegan`, yang menaruh clip yang sedang diputar ke scene baru. `Tampilan › Tempo dan birama adegan` menampilkan tempo dan birama untuk tiap scene.

Menu slot juga punya dua opsi untuk seluruh kisi: `Kembalikan track ke Playlist saat transport berhenti` dan `Aksi lanjutan di seluruh kisi`.

| Perintah | Tombol | Fungsinya |
|---|---|---|
| Pindah | Tombol panah | Memilih slot lain |
| Meluncurkan clip | `Enter` | Meluncurkan clip yang dipilih |
| Meluncurkan scene | `Ctrl+Enter` | Meluncurkan scene yang dipilih |
| Create Follow Action Chain | `Ctrl+Shift+Enter` | Merangkai clip yang dipilih |
| Menghapus clip | `Del` | Mengosongkan slot yang dipilih |
| Draw Mode | `B` | Seretan di lane otomasi menggambar step selebar grid, atau bebas dengan snap mati atau `Alt` ditahan, seperti di Ableton Live. Ada juga di `Opsi` |

## Set Ableton Live

Saat kamu membuka set Live, clip Session dan scene-nya masuk ke kisi clip, beserta pengaturan peluncurannya. `File › Ekspor › Set Ableton Live (.als)` menulis kisi itu kembali sebagai clip Session. `Opsi › Pengaturan umum` punya `Clip sesi dari set Live`, tempat `Playlist, setelah aransemen` menaruhnya di Playlist sebagai gantinya.

## Alur kerja Simple

`Tampilan › Tata letak › Sederhana (BandLab)` adalah satu jendela dengan track dan timeline, bergaya BandLab dan FL Studio Mobile, dan cocok untuk lagu pertama. `Tampilan › Dok track` menampilkan dock di bawah timeline untuk track terpilih, dengan tab `Efek`, `Instrumen`, `Keyboard`, dan `Editor`. Dalam alur kerja ini, menu `Bantuan` punya `Tur lagu pertama` dan `Layar selamat datang...`, yang menawarkan lagu pertama tujuh langkah, lagu demo, atau proyek kosong. Lihat [Layout Simple](/wiki/simple-layout/).

`Lirik`, `Not` dan `Pencocokan referensi...` di menu `Tampilan`, serta `Suara bersih` di menu insert Mixer, tersedia di setiap layout. Dalam alur kerja Simple, `Suara bersih` juga ada di menu track.

## Kembali

Pilih `Tampilan › Tata letak › Pattern (FL Studio)`. Tata letak jendela yang kamu punya di alur kerja Pattern kembali, dan jalur otomasi kembali ke pengaturan sebelumnya. Clip di kisi tetap ada di proyek.

## Baik diketahui

- Track yang meluncurkan clip tetap senyap di Playlist sampai kamu menekan `Kembali ke Playlist`. Opsi `Kembalikan track ke Playlist saat transport berhenti` melakukannya untukmu di setiap penghentian.
- Tombol baru pada grid (`B`, `Q`, `Ctrl+M`, `Ctrl+K`, dan lainnya) bekerja seperti ini hanya dalam alur kerja Clip-launch. Dalam alur kerja Pattern, tombol-tombol itu tetap berarti seperti di FL Studio.
- Scene dalam 6/8 memutar satu bar berisi tiga beat, karena meter menghitung not seperempat.
- Follow action ada untuk clip, bukan untuk scene.
- Jalur otomasi yang dinyalakan manual selama berada di alur kerja peluncuran klip tidak dipertahankan saat kamu kembali.
- Dengan alur kerja Pattern terpilih, tidak ada bagian kisi yang dimuat.
- Di alur kerja Clip-launch lagu terus diputar melewati clip terakhirnya, seperti Arrangement di Ableton Live, sehingga clip yang diluncurkan tetap berbunyi. Dengan region loop menyala, lagu berulang. Alur kerja Pattern dan sederhana kembali ke awal di akhir lagu, seperti FL Studio.

## Terkait

- [Playlist](/wiki/playlist/)
- [Pindahan dari Ableton Live](/wiki/coming-from-ableton/)
- [Mengimpor proyek](/wiki/importing-projects/)
- [Yang hanya dilakukan LYNX: alur kerja](/why/#workflows)

Entri ketiga adalah satu jendela untuk lagu pertama. Lihat [Tata letak sederhana](/wiki/simple-layout/).
