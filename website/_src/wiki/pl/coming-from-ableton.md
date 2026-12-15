---
source: 87922c9b71
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![Układ Clip-launch: siatka klipów ze scenami obok Playlisty](/assets/img/cliplaunch.webp)

LYNX SHARE startuje w układzie Pattern: Channel Rack, patterny i Playlist. Układ z uruchamianiem klipów jest opcjonalny i dodaje obok Playlisty siatkę klipów ze scenami. LYNX SHARE odczytuje i zapisuje sety `.als`. Nie jest powiązany z firmą Ableton.

Ta strona jest też dla użytkowników Bitwig Studio: siatka klipów działa tak samo, a pliki DAWproject Bitwiga (`.dawproject`) otwierasz przez `Plik › Otwórz...` i zapisujesz przez `Plik › Eksportuj › DAWproject (.dawproject)...`.

## Pierwsze kroki

1. **Wybierz układ.** Przy pierwszym uruchomieniu LYNX SHARE karta powitalna pyta, skąd przychodzisz. Kliknij `Ableton Live lub Bitwig`: otwiera się układ Clip-launch. Później przełączysz się na ten układ w każdej chwili przez `Widok › Styl układu › Układ z uruchamianiem klipów`.
2. **Wypełnij slot.** Przeciągnij sample lub pattern z Browsera do slotu albo kliknij pusty slot prawym przyciskiem i wybierz `Umieść tu wzorzec`.
3. **Uruchom.** Kliknij trójkąt po lewej stronie klipu albo trójkąt sceny w kolumnie `Sceny`, żeby uruchomić cały wiersz. Możesz też otworzyć jeden ze swoich setów `.als` (niżej).

Czym różni się od Live:

- Playlist to aranżacja, a jej ścieżki to kolumny siatki. Ścieżka, która uruchomiła klip, zostaje w siatce, dopóki nie naciśniesz `Powrót do Playlisty`.
- Poza siatką klawisze są jak w FL Studio. `Ctrl+Z` cofa jeden krok, a naciśnięty ponownie ponawia go.
- Tylko część własnych urządzeń Live jest konwertowana (zobacz Warto wiedzieć). Pluginy zewnętrzne przechodzą ze swoim stanem.
- Układ Pattern, czyli praca jak w FL Studio z Channel Rackiem i patternami, działa na tym samym projekcie.

## Otwórz set Live

1. Wybierz `Plik › Otwórz...` (`Ctrl+O`) i wskaż plik `.als`. Odczytywane są sety zapisane w Live 11 i Live 12.
2. Wybierz `Widok › Styl układu › Układ z uruchamianiem klipów`, aby pracować z siatką klipów, do której trafiają klipy sesji i sceny z setu.
3. Przełącznik `Grid / Both / Song` na pasku tytułu Playlisty pokazuje siatkę, Playlist albo oba naraz.
4. Wybierz `Plik › Zapisz`. Program zapyta, gdzie zapisać plik `.lynx`. Plik `.als` nie jest zmieniany.

`Widok › Styl układu › Układ Pattern (domyślnie)` wraca do poprzedniego trybu. Ten sam wybór jest w `Opcje › Ustawienia ogólne...`. Patterny i Channel Rack są dostępne w obu układach.

## Co odpowiada czemu

| W Live | W LYNX SHARE |
|---|---|
| Widok Session | Siatka klipów układu Clip-launch |
| Widok Arrangement | Playlist |
| Ścieżki | Ścieżki Playlisty, które są kolumnami siatki klipów |
| Sceny | Sceny, czyli wiersze siatki klipów. Scena może ustawiać tempo przy uruchomieniu |
| Kwantyzacja uruchamiania | `Globalne`, `Brak`, od 8 taktów do 1 taktu albo wartość nuty od 1/2 do 1/32, w razie potrzeby osobno dla każdego klipu |
| Tryby uruchamiania | `Wyzwalanie`, `Gate`, `Przełączanie` i `Powtórz` |
| Akcje następcze | Akcja A i Akcja B, każda z własnym prawdopodobieństwem |
| Przyciski stopu klipów | Pusty slot może mieć przycisk stopu |
| Back to Arrangement | `Powrót do Playlisty` |
| Tryby warp | `Miary`, `Tony`, `Tekstura`, `Re-Pitch`, `Złożony` i `Complex Pro` w widoku klipu układu Clip-launch; zobacz [Tryby rozciągania i warp](/wiki/stretch-and-warp-modes/) |
| Simpler, Sampler i racki perkusyjne | Samplery LYNX SHARE |
| Set `.als` | Plik projektu `.lynx` |

## Siatka klipów

Slot zawiera klip patternu albo klip audio.

- Ścieżka odtwarza naraz jeden klip. Uruchomiony klip zastępuje ten, który gra.
- Uruchomienie czeka na następny krok kwantyzacji uruchamiania.
- `Legato` zaczyna nowy klip od pozycji, do której doszedł zastępowany klip. `Pętla` ustawia się osobno dla klipu.
- Sceny można wstawiać, usuwać i zmieniać im nazwy.
- Ścieżka, która uruchomiła klip, milczy w Playliście, dopóki nie naciśniesz `Powrót do Playlisty`. Opcja oddaje ścieżki, gdy transport się zatrzyma.

Akcje następcze uruchamiają się po określonej liczbie taktów lub przejść klipu. Dostępne akcje to `Brak akcji`, `Stop`, `Odtwórz ponownie`, `Poprzedni`, `Następny`, `Pierwszy`, `Ostatni`, `Dowolny` i `Inne`. Przełącznik włącza lub wyłącza akcje następcze w całej siatce.

Zaznacz kilka klipów i wybierz w ich menu `Utwórz łańcuch akcji następczych` (`Ctrl+Shift+Enter`), jak w Live: każdy klip gra raz i przechodzi do następnego, a ostatni wraca do pierwszego. Audio upuszczone w siatce lub na Playliście układu Clip-launch jest dopasowywane warpem do tempa projektu (`Audio upuszczone w układzie Clip-launch podąża za tempem` w dodatkach LYNX).

## Co jest importowane z pliku .als

- Ścieżki MIDI, audio, grupowe i return, tempo, metrum, lokatory, pętla, ustawienia miksera (głośność, panorama, wyciszenie, solo, wysyłki) i ich automatyka.
- Pluginy VST2 i VST3 wraz ze stanem, jeśli ten sam plugin jest zainstalowany. Zobacz [Pluginy zewnętrzne](/wiki/plugins/).
- Klipy sesji i sceny trafiają do siatki klipów razem z trybem uruchamiania, kwantyzacją, legato, pętlą, akcjami następczymi i przyciskami stopu. Aby umieścić je zamiast tego na Playliście, po jednej sekcji na scenę, zmień `Klipy sesji z zestawów Live` w `Opcje › Ustawienia ogólne...`.
- Obwiednie klipów MIDI (automatyka klipów z Live), jako ścieżki zdarzeń patternu klipu. Obwiednie urządzeń, które nie są konwertowane, są wymienione w raporcie.
- Nuty poza granicami klipu. Klip, który gra raz, zachowuje je, więc wracają, gdy przesuniesz jego granice i gdy set jest ponownie eksportowany.
- Znaczniki warp.

## Eksport do pliku .als

1. Wybierz `Plik › Eksportuj › Set Ableton Live (.als)...`.
2. W `Zapisz dla` wybierz `Live 12` lub `Live 11 (otwiera się też w Live 12)`.
3. W `Próbki` skopiuj je do folderu projektu setu albo wskaż je tam, gdzie leżą.
4. Wybierz folder. Set zostanie zapisany jako `<name> Project/<name>.als`.

| Zapisywane | Niezapisywane |
|---|---|
| Ścieżka MIDI na każdy kanał, z nutami jako klipami MIDI | Własne instrumenty i efekty LYNX SHARE, poza Helix, który staje się Wavetable. Ich ścieżki i nuty zostają |
| Ścieżki audio z rozciąganiem, transpozycją, wzmocnieniem, fade'ami i trybem warp | Automatyka parametrów efektów |
| Grupy, returny i wysyłki | Trasy między insertami |
| Pluginy VST2 i VST3 wraz ze stanem | |
| Znaczniki oraz automatyka głośności, panoramy i tempa | |
| Obwiednie klipów MIDI dla głośności, panoramy i wysyłek ścieżki | |
| Siatka klipów jako klipy sesji i sceny, racki i Racki perkusyjne | |

Raport po eksporcie wymienia, co pominięto.

## Urządzenia Live i czym się stają

Gdy otwierasz set `.als`, każde urządzenie Live jest szukane w tej tabeli. Ustawienia i automatyka urządzenia przechodzą tam, gdzie tabela tak mówi; raport importu wymienia wszystko, co pominięto.

| Urządzenie Live | Czym staje się w LYNX SHARE |
|---|---|
| Simpler, Sampler | Kanał Sampler ze strefami, obwiedniami, filtrem i pętlą |
| Drum Rack, Instrument Rack, Audio Effect Rack | Drum Rack, Instrument Rack i Audio Effect Rack, z łańcuchami i makrami |
| Operator | Tetra |
| Wavetable | Helix |
| Meld | Braid |
| Drift | Wbudowany Synth |
| EQ Eight | Facet EQ |
| EQ Three | Prism Multiband (3 pasma) |
| Channel EQ | EQ |
| Utility | Utility |
| Delay, Echo | Echoform |
| Grain Delay | Echoform w trybie Pitch |
| Reverb | Atrium |
| Hybrid Reverb | Audio Effect Rack zbudowany z Atrium (Halo dla Shimmer), Fruity Convolver, Facet EQ i Utility |
| Compressor | Crest Compressor (Sentry Gate w trybie Expand) |
| Glue Compressor | Crest Compressor, styl Bus |
| Multiband Dynamics | Prism Multiband |
| Limiter | Apex Limiter |
| Gate | Sentry Gate |
| Saturator | Ember Saturator |
| Overdrive | Distortion |
| Amp | Fret Channel (w przybliżeniu) |
| Cabinet | Facet EQ (w przybliżeniu) |
| Pedal, Dynamic Tube | Ember Saturator (w przybliżeniu) |
| Drum Buss | Anvil Bus |
| Roar | Audio Effect Rack zbudowany z Ember Saturator lub Lo-fi, Filter, Facet EQ, Crest Compressor i Utility |
| Auto Filter, Auto Filter Legacy | Filter, z Peak Controllerem dla jego LFO lub followera obwiedni |
| Chorus-Ensemble, Chorus Legacy | Chorus |
| Auto Pan-Tremolo | Auto-pan (w przybliżeniu) |
| Auto Pan Legacy | Auto-pan, gdy jest używany jako panner |
| Phaser-Flanger | Fruity Phaser, Fruity Flanger lub Orbit (Doubler), zależnie od trybu |
| Spectrum | Wave Candy |
| Redux | Lo-fi |
| Erosion, Erosion Legacy | Corrode |
| Vinyl Distortion | Platter |
| Corpus | Soundboard |
| Spectral Time | Timeprism |
| Spectral Resonator | Harmonia |
| Looper | Pusty Edison albo wyciszony Utility |
| Arpeggiator | Arpeggiator kanału |
| Chord, Pitch, Velocity, Note Length | Zapisane w nutach klipów |
| MIDI Effect Rack | Jego urządzenia tak jak na ścieżce albo zapisane w nutach |
| Pluginy VST, VST3 i AU | Ten sam plugin, z zapisanym stanem |

Te urządzenia Live nie mają jeszcze odpowiednika. Są pomijane, a raport importu je wymienia: Analog, Electric, Tension, Collision, Impulse, Drum Sampler, External Instrument, Beat Repeat, Vocoder, Auto Shift, Shifter, Resonators, Redux Legacy, Filter Delay, Tuner, External Audio Effect, dawne Phaser, Flanger i Frequency Shifter, efekty MIDI Scale, Random i CC Control oraz urządzenia Max for Live. Pominięty instrument zostawia swoją ścieżkę z wbudowanym Synth, więc nuty nadal grają.

## Warto wiedzieć

- Wiele własnych urządzeń Live wchodzi jako własne urządzenia LYNX SHARE, z ustawieniami i automatyką: EQ Eight, EQ Three, Channel EQ, Compressor, Glue Compressor, Multiband Dynamics, Limiter, Gate, Utility, Reverb, Hybrid Reverb, Delay, Echo, Grain Delay, Auto Filter, Saturator, Overdrive, Roar, Erosion, Vinyl Distortion, Corpus, Chorus-Ensemble, Redux, Auto Pan, Drum Buss, Spectral Time, Spectral Resonator, Looper, Simpler, Sampler, Drift, Operator, Wavetable i Meld, a w przybliżeniu także Amp, Cabinet, Pedal, Dynamic Tube, Auto Pan-Tremolo i Phaser-Flanger. Pozostałe są pomijane i wymienione w raporcie importu.
- Racki Instrument i Audio Effect wchodzą ze swoimi łańcuchami, strefami i makrami, a Drum Rack staje się Drum Rackiem LYNX SHARE. Arpeggiator z Live staje się arpeggiatorem kanału. Pitch, Velocity, Chord, Note Length i Racki MIDI Effect są zapisywane w nutach.
- Raport importu wymienia, co pominięto.
- W widoku Device rack pokazuje urządzenia swoich łańcuchów w linii, a tryb Macro Map (przyciski `Mapa` racka) przypisuje parametr urządzenia do makra, tak jak w Live.
- Mikser sesji ma przełącznik Solo / Cue z Live, z wyjściem `Cue Out` na słuchawki i regulatorem `Głośność odsłuchu`.
- Live przycina klipy audio, które na siebie nachodzą, w wyeksportowanym secie.
- Znaczniki warp z setu Live są zachowywane przy imporcie i zapisywane z powrotem przy eksporcie.

## Powiązane

- [Playlist](/wiki/playlist/)
- [Układy](/wiki/layouts/)
- [Import projektów](/wiki/importing-projects/)
- [Formaty plików](/wiki/file-formats/)
- [Dwa tryby pracy w jednym programie](/why/#workflows)
- [Nauka: samouczki](/learn/)
