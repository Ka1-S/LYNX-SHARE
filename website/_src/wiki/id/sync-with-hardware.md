---
source: 133cd474e0
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Sinkronisasi menjaga dua mesin pada tempo yang sama dan posisi yang sama dalam lagu. LYNX SHARE bisa menjadi pemimpin (mengirim) atau pengikut (menerima clock). Keduanya ada di halaman MIDI: `Opsi › Pengaturan MIDI...` atau `F10`.

## Jadi pemimpin: kirim sinkronisasi

1. Di bawah `Perangkat output`, cari perangkatmu. Klik `Segarkan daftar perangkat` jika tidak ada.
2. Centang `Kirim sinkronisasi master`.
3. Pilih apa yang dikirim di kotak di sebelahnya:

| Pilihan | Yang dikirim |
|---|---|
| `MIDI clock` | 24 pulsa per not seperempat, dengan Start, Continue, Stop, dan Song Position Pointer. Terbaik untuk drum machine, sequencer, dan perangkat modular |
| `MTC 24 fps`, `MTC 25 fps` | MIDI Time Code pada laju film atau PAL |
| `MTC 30 fps (non-drop)`, `MTC 30 fps (drop)` | MTC pada 30 frame per detik |
| `MTC 29.97 fps (non-drop)`, `MTC 29.97 fps (drop)` | MTC pada laju NTSC |

MTC mengirim waktu lagu sebagai quarter frame, ditambah full frame saat posisi melompat. Pakai untuk perekam bergaya pita dan perangkat lunak video. Pakai `MIDI clock` untuk apa pun yang bekerja berdasarkan tempo.

4. Tekan play. Perangkat lain mulai bersama LYNX SHARE.

`Offset (ms)` menggeser sinkronisasi dari -1000 sampai 1000 ms. Nilai positif mengirimnya lebih lambat, nilai negatif lebih awal. Pakai saat perangkat tertinggal. Setiap output punya offset sendiri.

`Kirim all notes off` mengirim pesan all-notes-off ke perangkat saat LYNX SHARE mulai dan setelah ekspor. Saat kamu melompat ke tempat baru dengan `Reset plugin saat transport` menyala, ia juga mengirim all notes off pada setiap channel MIDI (CC 123), jadi tidak ada not yang menggantung.

## Jadi pengikut: clock eksternal

Di bawah `Sinkronisasi eksternal`, pilih sebuah input di `Sinkronisasi clock eksternal`. Input itu dinyalakan untukmu di bawah `Perangkat input`.

LYNX SHARE lalu mengikuti tempo clock, Start, Continue, Stop, dan Song Position Pointer. Ia merata-ratakan tempo selama beberapa ketukan agar tidak melompat pada setiap goyangan waktu kecil, dan mengabaikan perubahan di bawah 0,1 BPM. Jika menyimpang dari ketukan, ia menariknya kembali dengan perubahan kecepatan kecil. Selisih besar membuatnya melompat ke tempat yang benar.

`Offset sinkronisasi eksternal (milidetik)` memutar LYNX SHARE lebih lambat dengan nilai positif dan lebih awal dengan nilai negatif. Baris di bawahnya menunjukkan keadaan: `Tidak ada clock`, `Siap, tidak ada clock`, `Receiving clock ... BPM`, `Running: beat ..., ... BPM`, atau `Clock terlalu cepat!`.

## Perlu diketahui

- LYNX SHARE juga mengikuti MIDI Time Code di input yang sama bila tidak ada MIDI clock: ia mulai di posisi timecode, bermain dengan tempo proyek sendiri (MTC tidak membawa tempo), tetap dalam dua frame darinya, dan berhenti saat timecode berhenti. Baris di bawahnya lalu menampilkan `Mengikuti MIDI Time Code` dan posisinya.
- Tempo yang ditetapkan oleh clock tidak mengubah ukuran audio clip. Atur tempo akhir di proyek jika kamu butuh audionya cocok.
- Kamu bisa mengirim sinkronisasi sekaligus memainkan not ke synth hardware. Lihat [Memainkan synth hardware](/wiki/hardware-synth/).

## Terkait

- [Kontroler MIDI](/wiki/midi-controllers/)
- [Memainkan synth hardware](/wiki/hardware-synth/)
- [Pengaturan audio](/wiki/audio-setup/)
