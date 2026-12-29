---
source: d9c02627e2
review: machine-translated parts (.agr and .scr rows, round 190zx), native review due in 0.1.36; export with video, sections, converter: machine-translated in round 193c, native review due in 0.1.36
---
LYNX SHARE zapisuje projekty jako pliki `.lynx`. Otwiera też projekty innych programów, wczytuje typowe pliki audio oraz eksportuje audio, MIDI i projekty dla innych programów. Tabela wylicza każdy format wersji 0.1.33 alpha.

Projekt otwarty z formatu innego programu to import. `Plik › Zapisz` pyta wtedy, gdzie zapisać plik `.lynx`, a oryginalny plik nigdy nie jest zmieniany.

## Otwórz projekt z innego programu

1. Wybierz `Plik › Otwórz...` (`Ctrl+O`).
2. Wskaż plik `.flp`, `.als`, `.flm`, `.dawproject`, `.band`, `.blx`, `.mmp`, `.mmpz`, `.mid`, `.zip` lub moduł trackerowy (`.mod`, `.xm`, `.s3m`, `.it`).
3. Wybierz `Pomoc › Ostatni raport importu projektu`, żeby przeczytać, co zostało przybliżone lub pominięte.
4. Wybierz `Plik › Zapisz` i wskaż, gdzie zapisać plik `.lynx`.

## Formaty

| Format | Otwieranie | Zapis / eksport | Uwagi |
|---|---|---|---|
| `.lynx` | `Plik › Otwórz...` | `Plik › Zapisz`, z autozapisem | Własny format projektu LYNX SHARE (JSON). `Plik › Zapisz kopię dla starszego LYNX...` zapisuje kopię, którą otworzy 0.1.27, 0.1.28, 0.1.29, 0.1.30, 0.1.31 lub 0.1.32, i wymienia, czego ta wersja nie zachowa |
| `.zip` | `Plik › Otwórz...` rozpakowuje go do folderu i otwiera projekt w środku | `Plik › Eksportuj › Spakowany pakiet loopów...` | Otwiera też spakowaną paczkę pętli FL Studio |
| `.lynxpack` | Otwiera się po podsumowaniu. Partia jest scalana z projektem gospodarza | `Plik › Sesja online › Wyślij projekt...` | Projekt lub partia wysłana w [sesji online](/wiki/online-sessions/). Partie pluginów zewnętrznych podróżują jako rendery audio plus ustawienia pluginu |
| `.flp` | `Plik › Otwórz...` | `Plik › Eksportuj › Projekt FL Studio...`, projekt FL Studio 2026 albo spakowana paczka pętli | Natywne pluginy grają na odtworzonych silnikach o różnej dokładności. Paczki FLEX nigdy nie są otwierane. Przy eksporcie instrumenty i efekty tylko z LYNX są renderowane do audio albo zamieniane na najbliższy plugin FL, a modulatory są pomijane. Zobacz [Przejście z FL Studio](/wiki/coming-from-fl-studio/) |
| `.flm` | `Plik › Otwórz...` | `Plik › Zapisz kopię jako projekt FL Studio Mobile (.flm)...` | Projekt FL Studio Mobile. Częściowo: instrumenty inne niż MiniSynth, Transistor Bass, 3x Osc, GMSynth, SuperSaw, DW Sampler, Slicer i DirectWave grają wbudowanym syntezatorem. Eksport to kopia: zachowuje nuty, tempo, mikser, własne instrumenty FL Studio Mobile, DW Sampler, 3x Osc, zestawy perkusyjne, efekty oraz automatykę poziomu miksera, panoramy, efektów, DW Samplera i GMSynth, a sample leżą obok. W kopii pozostałe instrumenty zachowują nuty na MiniSynth, a efekty bez modułu FLM i automatyka innych celów (własne pokrętła syntezatorów, wtyczki innych firm) są pomijane; okno wypisuje to wszystko przed zapisem. |
| `.als` | `Plik › Otwórz...`, sety Live 11 i 12 | `Plik › Eksportuj › Set Ableton Live (.als)...`, dla Live 12 lub Live 11 | Przy imporcie urządzenia Live bez odpowiednika w LYNX SHARE są pomijane. Przy eksporcie własne instrumenty i efekty LYNX SHARE nie są konwertowane (Helix staje się Wavetable), a automatyka parametrów efektów i trasy insert do insertu są pomijane. Zobacz [Przejście z Ableton Live](/wiki/coming-from-ableton/) |
| `.dawproject` | `Plik › Otwórz...` | `Plik › Eksportuj › DAWproject (.dawproject)...` | Otwarty format wymiany Bitwiga, Studio One, Cubase i innych programów: ścieżki, foldery, klipy, nuty, audio ze znacznikami warp, automatyka, tempo, markery, mikser z wysyłkami oraz pluginy VST3, VST2 i CLAP z ich stanem. Efekty nut i wyrażenia MIDI są pomijane przy imporcie; siatka klipów, inne aranżacje i niektóre szczegóły pojedynczych nut przy eksporcie. Oba kierunki wymieniają, co pominięto |
| `.band` | `Plik › Otwórz...` (pakiet, jego plik `projectData` lub jego zip) | Nie | Projekt GarageBand 10 lub GarageBand na iOS, jako ścieżki Prostego układu. Częściowo: ścieżki instrumentów grają wbudowanym syntezatorem i perkusją, z wyjątkiem instrumentów Sampler z GarageBand na iOS. Projekty z GarageBand 11 i starszych nie są czytelne |
| `.blx` | `Plik › Otwórz...` lub jego folder przez import `Folder...` Prostego układu | Nie | Projekt BandLab pobrany przez Cakewalk lub Sonar, jako ścieżki Prostego układu z regionami, tempem, tonacją, miksem, automatyką głośności i panoramy oraz typowymi efektami. Częściowo: brzmienia instrumentów BandLab i inne pedały są wymienione w raporcie importu |
| `.mmp`, `.mmpz` | `Plik › Otwórz...`, upuszczenie na okno lub dwuklik w Browserze | Nie | Projekt LMMS 1.2 i 1.3: ścieżki Song Editora z ich patternami, edytor Beat/Bassline (Pattern) jako patterny, ścieżki sampli, automatyka głośności, panoramy, wysokości, poziomów miksera i tempa oraz mikser FX z wysyłkami. TripleOscillator gra na 3x Osc, AudioFileProcessor na Samplerze, Kicker na LYNX Kick, a Sf2 Player na LYNX Soundfont. Częściowo: inne instrumenty stają się pustymi kanałami Sampler, a efekty LADSPA, większość efektów LMMS, sample DrumSynth i kontrolery są wymienione w raporcie importu |
| `.mid`, `.midi` | `Plik › Otwórz...` tworzy nowy projekt. `Plik › Importuj › Plik MIDI...` i Piano Roll importują do bieżącego | `Plik › Eksportuj › Plik MIDI...` (`Ctrl+Shift+M`) | |
| `.mod`, `.xm`, `.s3m`, `.it` | `Plik › Otwórz...` | Nie | Moduły trackerowe (ProTracker, FastTracker 2, Scream Tracker 3, Impulse Tracker). Instrumenty stają się kanałami Sampler z ich samplami, utwór staje się klipami patternów ze zmianami tempa, a `Widok › Tracker` edytuje nuty. Częściowo: efekty takie jak slide, vibrato i arpeggio, obwiednie i zmiany głośności brzmiącej nuty są wymienione w raporcie importu |
| `.wav` | Jako sampel albo klip audio. Jego punkty cue i regiony są widoczne jako flagi na klipie, a `Kopiuj znaczniki pliku do Playlist` w menu klipu robi z nich znaczniki utworu | `Plik › Eksportuj › Plik WAV...`, 16-bit, 24-bit lub 32-bit float | Opcjonalnie dither, informacje o tempie, znaczniki pętli i znaczniki Playlisty |
| `.mp3` | Jako sampel albo klip audio | `Plik › Eksportuj › Plik MP3...` | Stały bitrate albo zmienny (VBR, jakość od 0 do 9) |
| `.ogg` | Jako sampel albo klip audio | `Plik › Eksportuj › Plik OGG...` | |
| `.flac` | Jako sampel albo klip audio | `Plik › Eksportuj › Plik FLAC...`, kompresja od 0 do 8 | Bezstratny na każdym poziomie |
| `.aif`, `.aiff` | Jako sampel albo klip audio | `Plik › Eksportuj › Plik AIFF...`, 16-bit lub 24-bit | |
| `.m4a`, `.aac` | Jako sampel albo klip audio | `Plik › Eksportuj › Plik M4A...` (`.m4a`) | AAC (oraz Apple Lossless w `.m4a`). Otwierane systemowym dekoderem w Windows i macOS; w Linuksie przez ffmpeg, jeśli jest zainstalowany (w przeciwnym razie LYNX SHARE podpowiada, jak go zainstalować). Wymieniane w Browserze jak inne sample. Eksport: AAC z systemowym enkoderem w Windows i macOS; niedostępne w Linuksie |
| `.wv` | Jako sampel | Nie | Sample WavPack, takie jak w paczkach FL Studio |
| `.opus`, `.webm`, `.weba`, `.mka` | Jako sampel lub klip audio | Nie | Opus (Ogg Opus, także wewnątrz `.ogg`) i audio WebM / Matroska z Opus lub Vorbis; LYNX SHARE czyta je sam na każdym systemie (bez ffmpeg). Plik `.webm` lub `.mkv` ze ścieżką wideo otwiera się jako wideo |
| `.sf2`, `.sf3` | Gra je LYNX Soundfont. Preset otwiera się też jako program DirectWave: `Otwórz w DirectWave` lub `Wyślij do zaznaczonego DirectWave` w Browserze albo `Otwórz program / bank...` w DirectWave | Nie | SoundFonty. W programie DirectWave strefy, pętle, strojenie, obwiednia głośności, filtr, obwiednia modulacji i vibrato trafiają na regulatory DirectWave |
| `.sfz` | Dwuklik w Browserze, upuszczenie na Channel Rack lub `Otwórz program / bank...` w DirectWave | Nie | Instrumenty SFZ z sampelami, które plik wymienia (gra je LYNX Soundfont) |
| `.dwp`, `.dwb` | Dwuklik w Browserze, upuszczenie na Channel Rack lub `Otwórz program / bank...` w DirectWave | Zapis programu i banku DirectWave | Programy i banki DirectWave. Sampli szuka się tam, gdzie szuka ich DirectWave |
| `.gig` | Jako kanał DirectWave | Nie | Instrumenty GigaStudio: warstwy velocity, round robin, sample release-trigger, keyswitche, pętle, strojenie, obwiednia amplitudy i sample skompresowane. Filtry, LFO i crossfade'y są wymienione w raporcie importu |
| `.nki` | Jako kanał DirectWave albo przez `Otwórz program / bank...` w DirectWave | Nie | Niechronione instrumenty Kontakt (Kontakt od 1 do 8): strefy, pętle, strojenie, round robin, grupy release-trigger i keyswitch. Instrument ze skryptami wnosi swoje sample i mapowanie. Chronione biblioteki są odrzucane i nigdy nie są odszyfrowywane: dla nich załaduj Kontakta jako plugin |
| `.exs` | Dwuklik w Browserze, upuszczenie na Channel Rack lub `Otwórz program / bank...` w DirectWave | Nie | Instrumenty EXS24 / Sampler z Logic |
| `.dspreset` | Dwuklik w Browserze, upuszczenie na Channel Rack lub `Otwórz program / bank...` w DirectWave | Nie | Presety Decent Sampler |
| `.ncw` | Jako sampel albo klip audio | Nie | Skompresowane sample Kontakta |
| `.fst` | Z Browsera | Nie | Preset natywnego pluginu FL Studio. Tylko dla pluginów, do których LYNX SHARE ma silnik |
| `.fsc` | Piano Roll i edytor zdarzeń | Piano Roll i edytor zdarzeń | Plik partii i automatyki FL Studio |
| `.agr` | `Importuj plik groove...` w Groove Pool | Nie | Plik groove Ableton Live: timing i akcenty nut szablonu, Base, Quantize, Timing, Random i Velocity. Własny Groove Pool setu Live przychodzi razem z `.als` |
| `.scr` | Na liście `Układ` w menu klawiatury do pisania, z folderu `Typing to piano` FL Studio i z własnego folderu LYNX SHARE | Nie | Układ klawiatury do pisania FL Studio. Częściowo: odczytywane są nuty klawiszy i zablokowane klawisze |
| `.lynxpreset`, `.fxp`, `.fxb`, `.vstpreset` | `Wczytaj plik presetu...` w menu presetów hostowanego pluginu | `Zapisz preset...` i `Eksportuj plik presetu...` | Presety pluginów zewnętrznych. `.fxp` i `.fxb` dotyczą pluginów VST2, a `.vstpreset` pluginów VST3, i tylko dopóki plugin działa wewnątrz LYNX SHARE |
| Plik wideo | `Plik › Importuj › Plik wideo...` umieszcza wideo na Playliście | `Wideo (MP4)` pod `Też zapisz` w oknie eksportu | Import używa dekoderów systemowych w Windows i macOS, a w Linuksie wymaga FFmpeg. Eksport wymaga FFmpeg |

## Inne eksporty

| Polecenie | Co robi |
|---|---|
| Opcja `Pliki` okna eksportu | Stemy: jeden plik na insert miksera, na kanał albo na kanał tylko z instrumentami |
| `Wyjścia sprzętowe, po jednym kanale (LYNX)` w polu `Kanały` okna eksportu | Jeden plik z kanałem dla każdego wyjścia urządzenia audio, tak jak pola wyjść Mixera kierują tam inserty (bazy 5.1 lub 7.1, stemy dla zestawu na żywo). WAV lub AIFF; FLAC do 8 kanałów |
| `Plik › Eksportuj › Wszystkie ścieżki Playlisty` | Jeden plik na ścieżkę Playlisty |
| `Plik › Eksportuj › Wszystkie grupy ścieżek Playlisty` | Jeden plik na grupę ścieżek |
| `Plik › Eksportuj › Mastering...` | Renderuje projekt i masteruje go do docelowej głośności, na twoim komputerze |
| `Plik › Eksportuj › Dla innych aplikacji...` | Jeden folder ze stemami, plikami MIDI, setem Ableton Live, projektem FL Studio, zgranym miksem i plikiem README, spakowany, jeśli chcesz |
| `Plik › Eksportuj › Kości projektu...` | Zapisuje presety i wyniki kanałów oraz efektów do folderu |

Okno eksportu renderuje utwór, bieżący pattern albo zaznaczenie w Playliście.

## Z wiersza poleceń

W Windows program to `LYNX.exe`. W macOS i Linuksie to `LYNX`.

```
LYNX.exe project.lynx                       open a project (any file File › Open takes)
LYNX.exe --export project.flp out.flac      render the song (wav, flac, ogg, mp3, aif; m4a on Windows and macOS)
LYNX.exe --stems project.flp base.wav       one WAV per mixer insert that has sound
LYNX.exe --export-flp project.lynx out.flp  write an FL Studio project
```

`--export`, `--stems` i `--export-flp` przyjmują jako wejście także plik `.als`.

## Warto wiedzieć

- Pliki audio dłuższe niż 30 sekund są strumieniowane z cache na dysku.
- Pliki `.flp`, `.als`, `.flm`, `.dawproject`, `.band`, `.blx` i `.mmp` / `.mmpz` nigdy nie są nadpisywane przy zapisie. Polecenia eksportu zapisują nowe pliki.
- Pliki `.wv`, `.opus`, `.webm`, `.weba` i `.mka` są tylko do odczytu.
- Plik `.zip` jest najpierw rozpakowywany do folderu, a potem otwierany jest projekt w środku.
- Własne pliki `.bwproject` programu Bitwig Studio się nie otwierają. Wyeksportuj z Bitwiga DAWproject i otwórz go, a z powrotem przejdziesz przez `Plik › Eksportuj › DAWproject (.dawproject)...`.

## Powiązane

- [Import projektów](/wiki/importing-projects/)
- [Eksport](/wiki/exporting/)
- [Wiersz poleceń](/wiki/command-line/)
- [Przejście z FL Studio](/wiki/coming-from-fl-studio/)
- [Przejście z Ableton Live](/wiki/coming-from-ableton/)
