# Store listing — Polski (pl-pl)

<!-- Format: see en-us.md. -->

## Title

LYNX SHARE

## Short description

Darmowy DAW o otwartym kodzie z trzema układami w jednym programie: patterny w stylu FL Studio (Channel Rack, Piano Roll, Playlist, Mixer), uruchamianie klipów w stylu Ableton Live i prosty układ w jednym oknie w stylu BandLab i FL Studio Mobile. Otwiera projekty .flp (także spakowane), .als, .flm, .dawproject, .band z GarageBand i .blx z BandLab, moduły trackerowe i pliki MIDI oraz eksportuje .flp, .als, .dawproject, .flm i pliki MIDI.

## Description

LYNX SHARE to darmowa cyfrowa stacja robocza audio o otwartym kodzie do tworzenia bitów i utworów. Ma trzy układy
w jednym programie i możesz przełączać się między nimi w dowolnej chwili, bez zmiany projektu:

• Patterny w stylu FL Studio (domyślnie): Channel Rack z sekwencerem krokowym, patterny, Piano Roll, Playlist z
aranżacjami i Mixer z insertami, sendami i sidechainem.
• Uruchamianie klipów w stylu Ableton Live: siatka klipów i scen, mikser sesji oraz widok klipu i urządzeń.
• Prosty układ, który łączy przystępny, jednookienkowy styl BandLab ze sposobem pracy FL Studio Mobile: ścieżki
i oś czasu, pętle, pady i szybkie nagrywanie, z prowadzonym pierwszym utworem.

Pierwsze uruchomienie pyta, skąd przychodzisz, i otwiera odpowiedni układ.

Został zbudowany tak, by pozostać lekki i szybki.

• Lekki: silnik audio bez blokad (lock-free), który rozkłada kanały i ścieżki miksera na rdzenie procesora, pomija nieaktywne kanały i strumieniuje długie pliki audio prosto z dysku.
• Kompletny: ponad 100 wbudowanych instrumentów i efektów – syntezatory (wavetable, FM i fizyczne modele instrumentów perkusyjnych melodycznych w LYNX Model), automaty perkusyjne, samplery, korektory EQ, kompresory, limitery, pogłosy, delaye, korekcja wysokości dźwięku, wizualizery i wiele więcej – plus modulatory (LFO, followery obwiedni, sekwencery krokowe i inne) dla każdego pokrętła.
• Twoje wtyczki: obsługuje instrumenty i efekty VST3, CLAP i VST2, opcjonalnie każdy we własnym procesie (sandbox), więc crash wtyczki nie położy całej sesji.
• Twoje projekty: otwiera projekty FL Studio (.flp, także spakowane) z patternami, nutami, mikserem, automatyką i samplami; otwiera i zapisuje sety Ableton Live 11/12 (.als) razem z klipami z Session; otwiera i zapisuje pliki DAWproject (.dawproject) dla Bitwiga, Studio One, Cubase i innych aplikacji; eksportuje .flp z powrotem do FL Studio, zapisuje kopie jako .flm dla FL Studio Mobile i eksportuje pliki MIDI; importuje projekty FL Studio Mobile (.flm, częściowo), GarageBand (.band, częściowo), BandLab (.blx, częściowo), LMMS (.mmp, .mmpz, częściowo) i pliki MIDI. Instrumenty DirectWave, SoundFont, GigaStudio (.gig), niezabezpieczone Kontakt (.nki), Decent Sampler (.dspreset) i Logic EXS24 (.exs) otwierają się jako kanały DirectWave, a plik wideo można umieścić na Playliście i wyeksportować razem z miksem. LYNX SHARE nie otwiera własnych plików .bwproject z Bitwiga: wyeksportuj z Bitwiga DAWproject.
• Moduły trackerowe: pliki .mod, .xm, .s3m i .it otwierają się z samplami, patternami i tempem, a wbudowany tracker
edytuje nuty.
• Szybsza aranżacja: ścieżka sekcji dla całych części utworu, klipy ścieżek z własnymi nutami, ukrywanie lub dezaktywacja ścieżek, by oszczędzić CPU, wyszukiwarka poleceń dla każdej akcji i dwa projekty otwarte obok siebie z kopiowaniem i wklejaniem między nimi.
• Wspólne tworzenie muzyki: wyślij projekt jako jeden plik albo edytuj go na żywo z maksymalnie trzema znajomymi, z szyfrowaniem end-to-end.
• Edycja audio: pluginy ARA 2, takie jak Melodyne, pracują bezpośrednio na klipach audio, polifoniczny edytor nut przesuwa i na nowo stroi pojedyncze nuty wewnątrz akordów, a audio można zamienić na MIDI.
• Niskie opóźnienia: ASIO (w tym własny sterownik ASIO LYNX SHARE dla dowolnego urządzenia), WASAPI w trybie współdzielonym i wyłącznym.
• Nagrywaj audio i MIDI (także MPE), edytuj audio, automatyzuj wszystko, renderuj do WAV, FLAC, MP3, OGG, AIFF, M4A lub stemów.
• Sample i presety: WAV (z punktami cue), AIFF, FLAC, OGG, MP3, M4A i SFZ; presety wtyczek w formatach .fst, .fxp, .fxb, .vstpreset i .lynxpreset.
• Działa offline: bez konta i nic nie łączy się z siecią, dopóki na to nie pozwolisz.
• Interfejs w 15 językach, w tym po polsku, angielsku, portugalsku, hiszpańsku, francusku, niemiecku, włosku, niderlandzku, rosyjsku, turecku, japońsku, koreańsku i chińsku.

Bez konta, bez subskrypcji, bez reklam i bez telemetrii. Anonimowy licznik sesji istnieje tylko jako przełącznik do włączenia, domyślnie wyłączony. LYNX SHARE to wolne oprogramowanie (GNU AGPL-3.0); kod źródłowy jest dostępny na GitHubie.

LYNX SHARE to niezależny projekt, niepowiązany z Image-Line ani Ableton i przez nie niepopierany. FL Studio i FL
Studio Mobile to znaki towarowe Image-Line Software; Ableton i Live to znaki towarowe Ableton AG. Inne nazwy produktów
są znakami towarowymi ich właścicieli.

LYNX SHARE jest w fazie beta: możesz jeszcze trafić na niedoróbki – zgłaszaj problemy na GitHubie.

## What's new

LYNX SHARE 0.1.35 jest szybszy niż 0.1.34 w każdym teście silnika (projekt testowy z 200 ścieżkami potrzebuje o 17 do 20 % mniej instrukcji na sampel), a cisza kosztuje teraz prawie nic. Projekty FL Studio brzmią bliżej FL: automatyka tempa ląduje w granicach jednego sampla od renderu FL, a natywne generatory FL renderują się tak, jak wywołuje je FL. Nowości: Master surround (5.1, 7.1, 7.1.4) z Surround Panner i eksportem wielokanałowym, edycje razor w stylu REAPER, nieskończone nuty i Porta z FL Studio w Piano roll, odsłuch Delta dla każdego efektu, długość kroku dla każdego wiersza Channel Rack, automatyka głośności przed efektami, Złagodź sybilanty i Wyrównaj klip, nowe detektory tonacji, tempa i akordów oraz opcjonalne zdalne sterowanie dla telefonów i aplikacji OSC. Strony Obwiednia / instrument i Funkcje różne oraz trzy karty okna pluginu są z FL Studio. Pole Wyszukiwanie i przełącznik układu na pasku narzędzi, paleta poleceń znajdująca pluginy i Pomoc › Pracuj jak ułatwiają znalezienie tego, co potrafi LYNX. Eksport do FL Studio zapisuje własne efekty FL z ich automatyką. Otwierają się instrumenty Decent Sampler i EXS24, audio Opus i WebM oraz binarne groove'y Live. Okna pluginów otwierają się od razu i rysują się mniejszym kosztem, a zapis nie zawiesza już okna. Wiele poprawek z waszych zgłoszeń, między innymi Synth1 w Windows oraz wyciszenie i solo ścieżki podczas odtwarzania utworu i Sytrus bez zainstalowanego FL Studio.

LYNX SHARE 0.1.33 to wydanie z nowymi funkcjami: natywne wtyczki FL Studio grają bez zainstalowanego FL Studio, natywne efekty dostają presety fabryczne, a Playlista dostaje przypięte ścieżki oraz wiersze Mastera i powrotów. Ponadto: znaczniki stretch, sample M4A i AAC, instrumenty SoundFont, .gig i Kontakt .nki w DirectWave, okno Save as i przełącznik efektów z FL Studio oraz mniej CPU po zatrzymaniu.

## Features

1. Trzy układy w jednym programie: domyślnie patterny w stylu FL Studio, uruchamianie klipów w stylu Ableton Live albo Prosty układ w stylu BandLab i FL Studio Mobile
2. Otwiera FL Studio (.flp i spakowane), Ableton Live (.als), FL Studio Mobile (.flm), DAWproject, GarageBand, BandLab, LMMS i MIDI; zapisuje .flp, .als, .dawproject, kopie .flm i MIDI
3. Ponad 100 wbudowanych instrumentów i efektów
4. Obsługuje wtyczki VST3, CLAP i VST2, opcjonalnie izolowane we własnym procesie
5. Audio o niskich opóźnieniach: ASIO, WASAPI współdzielony i wyłączny
6. Wielordzeniowy silnik, który zużywa mniej CPU i pamięci niż FL Studio na utworach demo FL Studio (zmierzone na jednym PC)
7. Nagrywanie audio i MIDI, edytor audio, klipy automatyki
8. Eksport do WAV, FLAC, MP3, OGG, AIFF, M4A i stemów
9. Interfejs w 15 językach, w tym po polsku
10. Darmowy i open source (AGPL-3.0): bez konta, bez reklam, bez telemetrii
11. Hosting pluginów ARA 2, polifoniczny edytor nut i zamiana audio na MIDI
12. Otwiera moduły trackerowe (.mod, .xm, .s3m, .it) i edytuje nuty we wbudowanym trackerze
13. LYNX Model: fizyczne modele marimby, wibrafonu, ksylofonu, dzwonków, dzwonów rurowych i kalimby
14. Modulatory dla każdego pokrętła: LFO, follower obwiedni, ADSR, kroki, losowość, makro, keytrack i velocity
15. Ścieżka sekcji, ukrywanie i dezaktywacja ścieżek oraz wyszukiwarka, która znajduje każde polecenie
16. Sesje online: edytuj projekt na żywo z maksymalnie trzema znajomymi, z szyfrowaniem end-to-end
17. Działa offline: bez konta i bez połączenia, dopóki na nie nie pozwolisz

## Search terms

- DAW
- produkcja muzyczna
- tworzenie bitów
- studio muzyczne
- edytor audio
- sekwencer MIDI
- host VST

## Screenshot captions

- 01-workspace.png — Obszar roboczy LYNX SHARE: przeglądarka, Playlist, Piano Roll, Channel Rack i Mixer
- 02-playlist.png — Aranżuj patterny, audio i automatykę w Playlist
- 03-piano-roll.png — Pisz melodie i akordy w Piano Roll
- 04-mixer.png — Miksuj z insertami, sendami, sidechainem i wbudowanymi efektami
- 05-instruments-effects.png — Sekwencer krokowy, wbudowane syntezatory i parametryczny korektor EQ
- 06-audio-editing.png — Edytuj pojedyncze nuty wewnątrz akordów w polifonicznym edytorze nut albo otwieraj klipy audio w Melodyne i innych pluginach ARA 2
- 07-chord-helper.png — Pomocnik akordów podpowiada pokrewne tonacje i akordy zapożyczone do zaznaczonego akordu
- 08-drum-machine.png — Zaprogramuj bit w automacie perkusyjnym w stylu BandLab w Prostym układzie
- 09-helix-plus.png — Helix, syntezator wavetable, z Helix+: trzeci oscylator, warstwy granularna i widmowa, 8 makr, rysowane LFO i efekty
- 10-song-lanes-tracker.png — Ścieżka sekcji i ścieżka akordów dla części i akordów utworu, wbudowany tracker i modulatory, które poruszają dowolnym pokrętłem
