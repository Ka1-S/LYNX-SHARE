---
source: 39fa82e8c1
---
![Browser po lewej stronie z trzema kartami, polem wyszukiwania, drzewem folderów i paskiem odsłuchu](/assets/img/wiki/browser-tree.webp)

Browser pokazuje Twoje foldery z samplami, zawartość bieżącego projektu i pluginy, które zna LYNX SHARE. `Alt+F8` pokazuje go lub ukrywa. Samo `F8` otwiera wybór pluginu, osobny pełnoekranowy widok wszystkich instrumentów i efektów.

## Wczytanie sampla do projektu

1. Naciśnij `Alt+F8`, aby pokazać Browser.
2. Na karcie `WSZYSTKO` kliknij folder, aby go otworzyć.
3. Kliknij plik audio, aby go posłuchać. `Up` i `Down` przechodzą po plikach i odtwarzają każdy z nich.
4. Przeciągnij plik na [Channel Rack](/wiki/channel-rack/), aby dostać nowy kanał z samplem, albo kliknij go prawym przyciskiem i wybierz `Otwórz w nowym kanale`.
5. Albo przeciągnij plik na [Playlist](/wiki/playlist/), aby dostać klip audio.

## Karty

| Karta | Pokazuje |
|---|---|
| WSZYSTKO | Bieżący projekt, bazę pluginów i każdy folder z samplami |
| PROJEKT | Tylko to, czego używa bieżący projekt: patterny, efekty, generatory, automatykę, pliki audio |
| Ulubione | Pliki i foldery oznaczone gwiazdką (prawy klik, potem `Ulubione`) |

## Przeglądanie i odsłuch

- Kliknij folder, aby go otworzyć lub zamknąć. Prawy klik otwiera menu (zwiń wszystko, pokaż w menedżerze plików).
- Kliknij plik audio, aby go posłuchać. Pasek odsłuchu pod listą pokazuje jego przebieg. Kliknij pasek, aby usłyszeć plik jeszcze raz, albo przeciągnij z niego tak, jakby to był sam plik.
- Panel nad paskiem odsłuchu pokazuje datę, rozmiar i ścieżkę zaznaczonego pliku.
- Lista zawiera każdy plik audio, który LYNX SHARE potrafi wczytać: WAV, AIFF, FLAC, OGG, Opus, audio WebM / Matroska, MP3, WavPack, M4A i AAC. Filtr `Audio` i menu Typy plików używają tej samej listy.

## Użycie sampla

| Działanie | Co robi |
|---|---|
| Dwuklik | Ponownie odtwarza plik, tak jak w FL Studio. Z dodatkiem LYNX `Dwuklik na sample w Browser dodaje go do nowego kanału (LYNX)`, a w układzie Clip-launch zawsze, dodaje nowy kanał z samplem |
| Prawy przycisk › `Otwórz w nowym kanale` | Nowy kanał z samplem |
| Przeciągnięcie do Channel Rack | Nowy kanał albo upuszczenie na wiersz, aby wczytać sampla właśnie tam |
| Przeciągnięcie do Playlisty | Klip audio |
| `Enter` | Wczytuje plik do zaznaczonego kanału |
| `Shift+Up` / `Shift+Down` | Przechodzi do poprzedniego lub następnego pliku i wczytuje go do zaznaczonego kanału |

Ostatni skrót pozwala przesłuchiwać różne sample na miejscu, gdy pattern gra.

Menu prawego przycisku sampla ma też `Wyślij do Playlisty jako klip audio`, `Otwórz w nowym kanale Samplera`, `Otwórz w nowym kanale Fruity Granulizer`, `Otwórz w nowym kanale Fruity Slicer`, `Otwórz w nowym kanale Slicex` i `Analizuj sampel...` (niżej).

## Inne typy plików

- **Projekt**: dwuklik go otwiera.
- **Plik MIDI**: dwuklik otwiera go jako projekt.
- **SoundFont lub SFZ**: klik daje odsłuch, dwuklik tworzy kanał LYNX Soundfont (albo wczytuje plik do zaznaczonego). Dla pliku `.sf2` lub `.sf3` prawy przycisk › `Otwórz w DirectWave` otwiera preset jako nowy kanał DirectWave, a `Wyślij do zaznaczonego DirectWave` wczytuje go do zaznaczonego kanału DirectWave.
- **Instrument DirectWave, GigaStudio lub Kontakt** (`.dwp`, `.dwb`, `.gig`, niezabezpieczony `.nki`): dwuklik albo prawy przycisk › `Otwórz w nowym kanale` tworzy z nim kanał DirectWave, a `Wyślij do zaznaczonego kanału` wczytuje go do zaznaczonego kanału DirectWave. Plik `.gig` z kilkoma instrumentami pyta, którego użyć. Zabezpieczone biblioteki Kontakt są odrzucane.
- **Preset miksera**: dwuklik wczytuje go na zaznaczone inserty Mixera albo przeciągnij go na insert.
- **Preset efektu**: przeciągnij go na insert Mixera.

## Baza pluginów

Pozycja Baza pluginów zawiera wbudowane instrumenty i efekty LYNX SHARE oraz zainstalowane pluginy. `Shift+F8` przeskakuje do niej.

- Kliknij instrument dwukrotnie, aby dodać go jako nowy kanał, albo przeciągnij go na Channel Rack.
- Kliknij efekt dwukrotnie, aby dodać go do zaznaczonego inserta [Mixera](/wiki/mixer/), albo przeciągnij go na insert lub na slot efektu.
- Kliknij plugin prawym przyciskiem i wybierz `Zmień nazwę...`, aby zmienić jego nazwę. Domyślnie nie ma do tego klawisza: `F2` to w FL Studio klawisz poprzedniego wyniku wyszukiwania.
- Kliknij plugin prawym przyciskiem i wybierz `Przenieś do folderu`, aby posortować pluginy w folderach. Menu slotu w Mixerze i menu dodawania w Channel Rack wymieniają wtedy każdy folder najwyższego poziomu.

## Analiza sampla

![Panel Analizuj sampel: tempo, tonacja, długość w taktach i głośność pętli, z przyciskami do użycia ich w projekcie](/assets/img/wiki/analyse-sample.webp)

`Narzędzia › Analizuj sampel...` otwiera panel, który czyta plik audio i podpowiada, jak użyć go w projekcie. Otwiera się też z menu prawego przycisku sampla w Browserze, z menu klipu audio na Playliście, z menu kanału w Channel Racku i przyciskiem `Analizuj` przy ostatnio pobranym pliku. Przeciągnij na panel plik lub link albo kliknij `Otwórz plik...`.

| Wiersz | Co pokazuje |
|---|---|
| `Tempo` | Tempo w BPM i pewność odczytu, na podstawie danych o tempie w pliku, jego nazwy lub dźwięku. ÷2 i ×2 poprawiają odczyt o połowę wolniejszy lub dwa razy szybszy |
| `Tonacja` | Tonacja z kodem Camelot i tonacja równoległa oraz tonacja i skala do ustawienia w NewTone lub Auto-Tune |
| `Długość` | Długość w taktach przy tempie projektu i przy własnym tempie pliku |
| `Głośność` | Głośność zintegrowana (LUFS) i true peak |

- `Użyj w projekcie` ustawia tempo i tonację projektu na te z sampla (zaznaczone; każde jako osobny krok cofania).
- `Dopasuj do tempa projektu` dopasowuje klip do tempa projektu przy jego własnej wysokości dźwięku (Auto-warp). Plik trafia najpierw na Playlistę.
- Przeciągnij przebieg na Playlistę lub do Channel Racka albo użyj `Wyślij do Playlisty`, `Edytuj w edytorze audio...`, `Notatki...` (Konwertuj na MIDI) oraz, dla klipu z Playlisty, `Stemy...`.

Analiza działa w tle i jest zapamiętywana dla każdego pliku, więc po ponownym otwarciu wartości pojawiają się od razu.

## Ostatnio pobrane

Pozycja `Ostatnio pobrane`, po Bazie pluginów, wymienia pliki audio, które w ciągu ostatnich 30 dni trafiły do twojego folderu Pobrane, od najnowszych, oraz pliki zapisane przez `Pobierz audio z linku...`. Niedokończone pobierania są pomijane. Wskaż plik i kliknij `Analizuj`, żeby otworzyć go w panelu analizy.

Folder jest obserwowany dopiero po pierwszym otwarciu pozycji, za pomocą powiadomień systemu o zmianach. Gdy pojawi się nowy plik audio, komunikat proponuje jego analizę. Kliknij pozycję prawym przyciskiem, żeby zobaczyć `Otwórz folder Pobrane`, `Otwórz folder Downloaded LYNX`, `Pobierz audio z linku...` i `Hide Recent downloads (Settings › LYNX extras)`. Przełącznik to `Ostatnio pobrane w Browserze (LYNX)` w Dodatkach LYNX, domyślnie włączony.

## Pobieranie audio z linku

`Narzędzia › Pobierz audio z linku...`, pole `Pobierz z linku` w panelu analizy albo link upuszczony na panel zapisuje plik z internetu w `Documents/LYNX/Downloaded`, wymienia go w Ostatnio pobranych i analizuje.

- Przyjmuje bezpośrednie linki do plików audio (`.wav`, `.mp3`, `.flac`, `.ogg`, `.m4a` i inne typy audio) oraz pozycje Internet Archive, z których wybiera pierwszy oryginalny plik audio.
- Wszystko inne jest odrzucane: pobierz to przeglądarką, a LYNX SHARE wymieni to w Ostatnio pobranych.
- Plik, który okaże się nie być audio, jest usuwany. W trybie offline nic nie jest pobierane i nic nie jest nadpisywane.

Pobieraj i używaj tylko audio, do którego masz prawa: odpowiadasz za nie i za przestrzeganie regulaminu strony.

## Karta PROJEKT

Patterny wymienione tutaj możesz kliknąć, aby uczynić je bieżącym patternem, kliknąć dwukrotnie, aby otworzyć je w [Piano Roll](/wiki/piano-roll/), albo przeciągnąć na Playlist. Sekcja bieżącego projektu wymienia też historię cofania: kliknij krok, aby do niego wrócić.

## Wyszukiwanie

`Ctrl+F` ustawia kursor w polu wyszukiwania. Pole przeszukuje zaznaczony folder (lub wszystkie foldery) i podfoldery. Na karcie PROJEKT przeszukuje elementy projektu.

Wszystkie słowa muszą pasować. Pole przyjmuje też `OR`, minus do wykluczenia słowa i symbole wieloznaczne `*`:

```
kick -loop
snare OR clap
hat*.wav
```

Foldery są indeksowane w tle. `Odśwież indeks wyszukiwania` w menu Browsera buduje indeks od nowa.

## Własne foldery

Użyj `Dodaj folder` na liście folderów Browsera, aby dodać folder z samplami, projektami lub SoundFontami. Foldery wyszukiwania znajdziesz w `Opcje › Ustawienia plików (foldery wyszukiwania)`.

## Klawisze

Klawisze strzałek, `Enter`, `F2` i `F3` działają, gdy Browser ma fokus.

| Polecenie | Klawisz | Co robi |
|---|---|---|
| Pokaż Browser | `Alt+F8` | Pokazuje lub ukrywa Browser |
| Wybór pluginu | `F8` | Otwiera pełnoekranowy wybór pluginu |
| Baza pluginów | `Shift+F8` | Przeskakuje do pozycji Baza pluginów |
| Wyszukiwanie | `Ctrl+F` | Ustawia kursor w polu wyszukiwania |
| Krok i odsłuch | `Up` / `Down` | Zaznacza poprzedni lub następny plik i go odtwarza |
| Zamknij folder | `Left` | Zamyka folder albo przechodzi do folderu nadrzędnego |
| Otwórz folder | `Right` | Otwiera folder |
| Wczytaj | `Enter` | Wczytuje plik do zaznaczonego kanału |
| Krok i wczytanie | `Shift+Up` / `Shift+Down` | Przechodzi do poprzedniego lub następnego pliku i wczytuje go do zaznaczonego kanału |
| Poprzedni wynik wyszukiwania | `F2` / `Shift+F3` | Zaznacza poprzedni element pasujący do wyszukiwania |
| Następny wynik wyszukiwania | `F3` | Zaznacza następny element pasujący do wyszukiwania |
| Zwiń strukturę | `Ctrl+Up` | Zamyka wszystkie foldery |

## Warto wiedzieć

- Usunięcie folderu z listy nie kasuje go z dysku.
- `F8` i `Alt+F8` to dwie różne rzeczy. `F8` to wybór pluginu, `Alt+F8` to Browser.
- Wyniki wyszukiwania pochodzą z indeksu budowanego w tle. `Odśwież indeks wyszukiwania` w menu Browsera buduje go od nowa.
- `Enter` wczytuje plik do zaznaczonego kanału. Dwuklik na samplu tylko go odtwarza, chyba że włączony jest dodatek LYNX `Dwuklik na sample w Browser dodaje go do nowego kanału (LYNX)` (układ Clip-launch zawsze go dodaje).

## Powiązane

- [Channel Rack](/wiki/channel-rack/)
- [Pluginy zewnętrzne](/wiki/plugins/)
- [Formaty plików](/wiki/file-formats/)
- [Cofanie i historia](/wiki/undo-history/)
- [Instrumenty i efekty](/instruments-and-effects/)
