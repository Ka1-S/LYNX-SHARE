---
source: 034d49993c
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Meter `CPU` di toolbar menunjukkan seberapa banyak satu inti prosesor dipakai oleh audio. 100 % berarti satu inti sibuk selama audio berlangsung. Saat mendekati puncak, suara berderak. Langkah-langkah di bawah berurutan dari yang tercepat sampai yang terbesar.

## 1. Cari yang berat

1. Buka `Alat › Monitor performa plugin...` (klik dua kali meter `CPU` juga membukanya).
2. Putar lagu. Setiap plugin atau efek bawaan menjadi satu baris, dengan `Sekarang`, `Rata-rata`, `Peak`, `Terlama`, dan `Lonjakan`.
3. Klik sebuah kolom untuk mengurutkan. `Hanya plugin` menyembunyikan instrumen dan efek milik LYNX SHARE sendiri. `Bekukan` menghentikan angka bergerak agar bisa kamu baca, dan `Reset saat diputar` memulai rata-rata dari awal setiap kali kamu menekan play.
4. Lihat `Terlama` dan `Lonjakan`. Plugin yang satu panggilannya memakan hampir separuh waktu buffer adalah yang membuat suara tersendat, meskipun rata-ratanya rendah.

Saat suara putus, petunjuk juga menyebut channel atau efek paling lambat di blok itu. Lihat [Pemecahan masalah](/wiki/troubleshooting/).

## 2. Smart disable

Efek atau instrumen dengan Smart disable tidak dipanggil saat tidak ada yang dimainkan, jadi nyaris tidak memakan apa-apa saat senyap. Ini menyala secara bawaan.

- Di `Opsi › Pengaturan audio...`, bagian `CPU` punya `Smart disable`. Jika kamu mematikannya, setiap efek diproses terus-menerus, apa pun kata sakelarnya sendiri.
- `Smart disable untuk plugin instrumen baru` memberi setiap channel instrumen baru sakelar itu. Plugin lalu tidak dipanggil selama tidak menerima not dan suaranya sudah senyap selama 4 detik.
- Menu slot efek dan menu jendela plugin punya `Smart disable` untuk satu plugin.
- `Alat › Makro › Alihkan smart disable untuk semua plugin` menyalakannya untuk semuanya sekaligus. LYNX SHARE menampilkan tip dengan item ini saat ia mati di banyak efek.

Plugin dengan tail panjang, seperti reverb, terus berbunyi sampai tail-nya sepi. Plugin yang membuat suara sendiri (instrumen tanpa not, generator noise) sebaiknya tidak menyalakannya.

## 3. Efek yang berat

Sebagian besar efek milik LYNX SHARE sendiri murah. Beberapa jauh lebih berat daripada yang lain, terutama yang memodelkan banyak hal atau bekerja pada seluruh spektrum: misalnya `Fruity Convolver`, `Ember Saturator`, `Quell Denoiser`, `Prism Multiband`, `LuxeVerb`, `Timeprism`, dan reverb panjang. Beberapa instrumen, seperti `Kepler`, `Morphine`, dan `Ogun`, juga berat.

- Pakai salah satunya di sebuah bus, bukan di setiap channel.
- Turunkan kualitas atau oversampling efek berat saat menulis, dan naikkan untuk ekspor.
- `Kualitas resampling` di `Opsi › Pengaturan audio...` lebih mahal pada 64 titik ke atas. Ekspor selalu memakai sinc 32 titik.
- Freeze channel yang berat: klik kanan di Channel rack dan pilih `Bekukan`. Lihat [Channel rack](/wiki/channel-rack/).

## 4. Ukuran buffer

Di `Opsi › Pengaturan audio...`, `Ukuran buffer` yang lebih besar memberi CPU lebih banyak ruang dan lebih sedikit derak, sedangkan yang lebih kecil merespons lebih cepat saat kamu bermain keyboard. Naikkan saat mixing dan turunkan saat merekam. Lihat [Pengaturan audio](/wiki/audio-setup/).

## 5. Render ahead

`Render lebih dulu (CPU lebih ringan pada buffer kecil)` ada di bagian `CPU` pada `Opsi › Pengaturan audio...`. Ini menyala secara bawaan. Track yang tidak dimainkan secara langsung di-render sedikit lebih awal di thread lain, sehingga proyek berat bisa memakai buffer kecil. Input, channel yang kamu mainkan, dan semua yang mereka umpankan tetap real-time. Suntingan pada salah satu track lain bisa terdengar terlambat hingga sekitar 25 ms. Jika itu mengganggu, matikan.

`Pemrosesan generator multithread` dan `Pemrosesan mixer multithread` ada di bagian yang sama. Keduanya dapat menaikkan performa CPU pada komputer dengan beberapa inti.

## Seberapa besar bedanya?

Di komputer pembuatnya, proyek demo FL Studio sendiri, Thief dan Exoplanet, diputar dengan LYNX SHARE pada sekitar 0,4 kali CPU yang dipakainya di FL Studio. Set Live dengan reverb berat diputar pada sekitar 0,6 kali CPU-nya di Live. Ini pengukuran di satu komputer, bukan janji, dan pluginmu menentukan sisanya.

## Terkait

- [Siapkan audiomu](/learn/audio-setup/)
- [Pemecahan masalah](/wiki/troubleshooting/)
- [Channel rack](/wiki/channel-rack/)
