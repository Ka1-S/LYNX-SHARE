---
source: 9984128a33
review: machine-translated, native review due in 0.1.36 (round 190yq)
---
Każdy kanał w [Channel Racku](/wiki/channel-rack/) ma okno ustawień. Pasek u góry zawiera własne kontrolki kanału. Karty po lewej stronie paska wybierają stronę: stronę instrumentu, `Ustawienia obwiedni / instrumentu` dla Samplera i syntezatora oraz `Funkcje różne`, stronę z kluczem. Każdy kanał ma jedno okno. Jego tytuł to nazwa kanału z insertem Mixera w nawiasie.

## Otwórz okno

- Kliknij przycisk z nazwą kanału w Channel Racku. Kliknij go ponownie, żeby zamknąć okno.
- Kliknij prawym nazwę kanału. Kanał Samplera ma `Ustawienia samplera (wysokość, obwiednia, odwrócenie)...`, syntezator ma `Ustawienia syntezatora (oscylatory, obwiednia, filtr)...`, a inne kanały z oknem mają `Ustawienia kanału...`.
- `Funkcje różne (polifonia, grupy cięcia, arpeggiator)...` w tym samym menu otwiera okno na stronie `Funkcje różne`. Działa dla każdego kanału.
- Upuść sample na rack: otworzy się okno nowego kanału. Przytrzymaj `Alt` przy upuszczaniu, żeby zostało zamknięte.

Kanał z hostowanym pluginem otwiera zamiast tego własne okno pluginu. Dla takiego kanału `Funkcje różne...` otwiera okno z samą stroną `Funkcje różne`.

`Widok › Wyrównaj wszystkie edytory kanałów` (`Shift+F12`) przenosi każde otwarte okno kanału na miejsce okna aktywnego. W układach Clip-launch i Simple pozycja jest w `Widok › Okna i narzędzia`.

## Pasek nagłówka

| Element | Co robi |
|---|---|
| `WŁ.` | Włącza lub wyłącza kanał (wyciszenie) |
| `PAN` | Panorama kanału |
| `VOL` | Głośność kanału |
| `PITCH` | Stroi kanał w zakresie ustawionym przez RANGE. Wartość jest w centach |
| `RANGE` | O ile półtonów gałka PITCH sięga w każdą stronę, od 0 do 48. Domyślnie 2 |
| `TRACK` | Insert Mixera, przez który gra kanał. Przeciągnij go lub użyj kółka, żeby wybrać inny. Dwuklik pokazuje ten insert w [Mixerze](/wiki/mixer/). Jego menu prawego przycisku ma `Przypisz do wolnej ścieżki miksera` |

Kliknij gałkę prawym, żeby zobaczyć menu jej wartości. PAN, VOL i PITCH można automatyzować. Zatrzymaj mysz nad kartą, żeby zobaczyć jej nazwę.

## Pasek tytułu okna

Gdy okno jest zadokowane w oknie głównym, jego pasek tytułu ma więcej przycisków:

| Element | Co robi |
|---|---|
| ▸ (`Menu pluginu`) | Menu kanału: `Piano roll`, `Zastąp`, `Usuń...`, presety, `Nazwa, kolor i ikona...`, `Zmień kolor...`, `Losowy kolor`, `Skalowanie` i `Odłączony`. Pozycje, których okno nie obsługuje, są wyszarzone. Jego kolumna `Kanał` ma `Zapisz stan kanału jako...`, `Przeglądaj stany kanałów` i `Kieruj do wolnej ścieżki miksera` (`Ctrl+L`) |
| Zębatka (`Pokaż / ukryj nagłówek`) | Ukrywa lub pokazuje pasek nagłówka. Okno każdego kanału zapamiętuje wybór |
| `-` (`Zwiń do paska tytułu`) | Zwija okno do paska tytułu. Kliknij ponownie, żeby przywrócić całe okno. Następnym razem okno otworzy się tak samo |
| Nazwa presetu i strzałki | Widoczne dla instrumentów z presetami. Kliknij nazwę, żeby zobaczyć listę, albo przełączaj strzałkami |

Kliknij pasek tytułu prawym, żeby zmienić nazwę kanału. `Skalowanie` ustawia rozmiar okna: `Host` albo wartość procentowa. Rozmiar jest zapisywany w projekcie.

`Odłączony` pokazuje, czy okno pływa samodzielnie zamiast być zadokowane. Ustawia to `Odłączaj wszystkie nowe pluginy` w [Ustawieniach](/wiki/settings/).

## Strony

| Karta | Pokazywana dla | Co zawiera |
|---|---|---|
| `Ustawienia sampla` | Kanałów Samplera i kanałów klipów audio | Sample i sposób jego odtwarzania (patrz niżej) |
| `Edytor pluginu` | Pozostałych wbudowanych instrumentów | Własne ustawienia instrumentu |
| `Ustawienia obwiedni / instrumentu` | Samplera i syntezatora | Obwiednie filtra i wysokości oraz LFO |
| `Opcje pluginu` | Fruity Slicer i niektórych innych silników FL, zamiast `Ustawienia obwiedni / instrumentu` | Obwiednie i LFO głosu (Panning, Volume, Mod X, Mod Y, Pitch) oraz jego filtr |
| `Macierz modulacji` | Braid | Które źródło (obwiednia, LFO lub MIDI) porusza które gałki Braida i jak mocno |
| `Funkcje różne` | Każdego kanału | Poziomy, polifonia, czas, tracking, grupy cięcia, arpeggiator, echo delay |

Okno Samplera zachowuje jeden rozmiar na wszystkich kartach. Inne okna przyjmują rozmiar pokazywanej karty.

## Strona Sample

| Element | Co robi |
|---|---|
| Wiersz `Plik` | Przycisk wczytywania (`Wczytaj plik sample... / Historia sampli`), `Zlokalizuj sample w Browserze` i `Usuń sample` |
| `Zawartość` | Opcje wczytywania z FL, zachowane dla projektów FL, oraz `Tryb usuwania trzasków` |
| `Odtwarzanie` | `Przesunięcie początku`, `Początek` i `End` pętli, `Użyj punktów pętli` i `Pętla ping-pong` |
| `Rozciąganie czasu` | `Pitch`, `Mnoż`, `Czas` i pole `Tryb`. Zobacz [Tryby rozciągania i warpu](/wiki/stretch-and-warp-modes/) |
| `Efekty obliczane z góry` | `Usuń DC offset`, `Normalizuj`, `Odwróć`, `Odwróć polaryzację`, `Przenikanie stereo`, `Zamień kanały stereo` oraz gałki `Początek smp`, `Długość`, `Wej.`, `Wyj.`, `Crossfade` i `Przytnij` |
| Przebieg fali | Kliknij, żeby odsłuchać sample. Kółko powiększa. Przeciągaj znacznik startu i linie pętli. Prawy klik otwiera menu z `Odśwież`, `Zapisz jako...`, `Zlokalizuj plik` i `Edytuj w edytorze audio` |

Upuszczenie sampla z [Browsera](/wiki/browser/) na przebieg fali zastępuje sample kanału.

### Dodatki LYNX

Pod przebiegiem fali grupa `Dodatki LYNX` zawiera kontrolki Samplera, dla których strona FL Studio nie ma miejsca: `Gain`, `Attack`, `Decay`, `Sustain`, `Release`, `Cutoff`, `Rezonans`, typ filtra (`Low-pass`, `Band-pass`, `High-pass`, `Notch`), `Ucina sam siebie` (nowa nuta ucina poprzednią, dobre do hi-hatów i 808), `Porta` oraz `Modulacja (obwiednie i LFO)...`.

Kanał klipu audio nie ma grupy `Odtwarzanie` ani dodatków LYNX, bo klip Playlisty odtwarza cały swój sample.

## Strona Misc

| Sekcja | Co zawiera |
|---|---|
| `Regulacja poziomów` | Przesunięcia względem wartości z nagłówka: `Panorama`, `Vol`, `Mod X`, `Mod Y` |
| `Polifonia` | `Maks` (największa liczba nut naraz), `Slide` (czas glide), `Porta` i `Mono` |
| `Czas` | `Gate` (długie nuty są ucinane do tej długości), `Shift` (opóźnia nuty, do jednego kroku), `Swing` i `Pełne porta` |
| `Śledzenie` | `Vol` lub `Tonacja`, potem `Panorama`, `Mod X`, `Mod Y` i `Średnie`: jak velocity lub klawisz nuty porusza te wartości |
| `Grupa` | Dwa pola liczbowe, `Tnie` (grupa, którą ten kanał ucina) i `Przez` (grupa, która ucina ten kanał), oraz `Ucina sam siebie`. Nuta tego kanału zatrzymuje kanały, których pole `Przez` zawiera grupę z jego pola `Tnie`. `Ucina sam siebie` to ten sam przełącznik co `Ucina sam siebie` na stronie Sample |
| `Arpeggiator` | Sześć przycisków kierunku w tytule sekcji (`Wył.`, `Up`, `Down`, `W górę i w dół`, `W górę i w dół (sticky)`, `Losowo`), gałki `Czas` (czas kroku) i `Gate`, pola liczbowe `Zakres` i `Powtórz`, `Slide` oraz lista `Akord` |
| `Echo delay / tryb fat` | `Feed`, `Panorama`, `Mod X`, `Mod Y`, `Pitch`, `Czas`, `Echa`, `Ping pong` i `Tryb fat` |
| `Pryma` | `Resetuj` (do C5), `Włącz główny pitch`, `Dodaj do tonacji`, suwak `Dostrojenie` (od środka) i klawiatura do wyboru prymy |

## Powiązane

- [Channel Rack](/wiki/channel-rack/)
- [Tryby rozciągania i warpu](/wiki/stretch-and-warp-modes/)
- [Edytor audio](/wiki/audio-editor/)
- [Mixer](/wiki/mixer/)
