---
source: b00f9c203e
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
## Mixer

![Mixer dengan satu strip per track](/assets/img/learn/mixing-basics-1.webp)

1. Buka Mixer dengan `F9`. Setiap track memiliki strip: nama, pan, fader, mute, solo, dan meter.
2. Strip Master, di sebelah kiri, adalah yang Anda dengar dan yang ditulis saat ekspor.

## Level dan pan

![Fader yang ditarik turun](/assets/img/learn/mixing-basics-2.webp)

1. Seret fader untuk mengatur level track. Atur level dulu, sebelum efek apa pun.
2. Kenop di atas fader memutar track ke kiri atau kanan.

Saat Anda mem-pan sebuah suara, levelnya ikut berubah sedikit. Di LYNX SHARE, seperti di FL Studio, track yang di-pan ke tengah diputar pada level normalnya (0 dB). Makin jauh kenop diputar, sisi yang Anda tuju makin keras, sampai 3 dB lebih keras di tepi paling ujung, sedangkan sisi satunya memudar sampai hilang. Jadi suara yang di-pan penuh ke kiri atau kanan sedikit lebih keras daripada suara yang sama di tengah. Ingat hal ini saat mengatur level, dan periksa lagi keseimbangannya setelah mem-pan sesuatu jauh ke samping.

Ini adalah hukum pan `Sirkular` milik FL Studio. Proyek bisa memakai hukum `Segitiga`, yang sisi kerasnya tidak pernah mendapat tambahan. Pilihannya ada di `Opsi › Pengaturan proyek (tempo, birama)...`, di bawah `Hukum panning`. Proyek dari FL Studio membawa pengaturannya sendiri.

## Mute, solo, dan meter

![Solo pada satu track](/assets/img/learn/mixing-basics-3.webp)

1. Sakelar hijau membisukan track; klik lagi untuk mengembalikannya.
2. `S` men-solo track: hanya ia yang terdengar. Klik lagi agar semuanya terdengar.
3. Perhatikan meter Master: jaga puncak tertinggi agar tidak masuk zona merah.

## Headroom

1. Di dalam LYNX SHARE, sebuah track atau Master bisa melewati 0 dB tanpa kerusakan: mix dihitung dengan ruang yang jauh lebih besar daripada yang dimiliki sebuah file.
2. Apa yang keluar dari LYNX SHARE memiliki batas atas. Kartu suara, serta ekspor 16-bit atau 24-bit, MP3, OGG, dan M4A, memotong setiap sample di atas skala penuh menjadi skala penuh. Tidak ada soft clipper di Master, jadi over yang keras terdengar kasar. WAV 32-bit float menyimpannya.
3. Sisakan beberapa dB headroom: turunkan fader alih-alih mendorong Master, atau pasang limiter paling akhir di Master.

Lihat juga [Mixer](/wiki/mixer/).
