---
source: 548099bc59
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Aby odtworzyć sample w innym tempie bez zmiany wysokości dźwięku, LYNX SHARE go rozciąga. Jest kilka sposobów i każdy pasuje do innego dźwięku. Wynik jest renderowany w tle i trzymany w cache, więc pierwsze odtworzenie po zmianie może potrzebować chwili.

## Gdzie wybrać tryb

| Gdzie | Jakie tryby wymienia |
|---|---|
| Okno ustawień kanału, sekcja `Rozciąganie czasu`, pole `Tryb` | `Resampling`, `Ogólne`, `Perkusja / transjenty`, `Wokal / mono`, `Miary`, `Tony`, `Tekstura`, `Złożony` |
| Widok klipu audio w [układzie Clip-launch](/wiki/layouts/), pole trybu warp | `Miary`, `Tony`, `Tekstura`, `Re-Pitch`, `Złożony`, `Complex Pro`, a pod linią `Ogólne`, `Perkusja / transjenty`, `Wokal / mono` |
| `Narzędzia › Makra › Przełącz wszystkie kanały klipów audio na` i `Przełącz zaznaczone kanały klipów audio na` | `Resampling`, `Ogólne`, `Perkusja / transjenty`, `Wokal / mono`, `Miary`, `Tony`, `Tekstura`, `Złożony` dla wszystkich lub zaznaczonych klipów audio |

W układzie Clip-launch przycisk `Warp` włącza lub wyłącza podążanie za tempem. Gdy jest wyłączony, sample gra we własnym tempie. Zmiana trybu tam dotyczy tylko tego klipu: jeśli inne klipy grają to samo audio, ten dostaje własną kopię.

## Tryby

| Tryb | Najlepszy do | Uwagi |
|---|---|---|
| `Resampling` (`Re-Pitch` w widoku klipu) | Dźwięków, w których zmiana wysokości nie przeszkadza, jak zwolnienie w stylu taśmy, risery czy efekty dźwiękowe | Prędkość i wysokość zmieniają się razem. Brak artefaktów rozciągania i najmniejsze obciążenie CPU |
| `Ogólne` | Pełnych miksów, akordów, padów, wszystkiego, co ma wiele dźwięków naraz | Uniwersalny tryb FL. Zaimportowane utwory FL z samplem z zachowaniem wysokości zwykle grają w nim |
| `Perkusja / transjenty` | Pętli perkusyjnych i dźwięków perkusyjnych, szarpanych | Zachowuje ostre ataki. Użyj go zamiast `Ogólne`, gdy mocno przyspieszasz pętlę perkusyjną |
| `Wokal / mono` | Jednego głosu lub jednego instrumentu, jak zaśpiewana linia albo bas | Gładki dla pojedynczych dźwięków. Nie do pełnych miksów |
| `Miary` | Rytmicznych pętli z wyraźnymi uderzeniami | Tnie audio na kawałki i przesuwa kawałki. Ustawienia: `Preserve` (gdzie ciąć: na transjentach lub na siatce od 1 taktu do 1/32), `Loop Off / Loop Forward / Loop Back-and-Forth` dla tego, co wypełnia lukę przy zwalnianiu, oraz `Obwiednia transjentów` (fade na każdym kawałku) |
| `Tony` | Pojedynczych linii melodycznych, basu, instrumentów solowych | Dostrojony do dźwięku o określonej wysokości. Ustawienie: `Rozmiar ziarna` |
| `Tekstura` | Padów, ambientu, szumiących lub złożonych dźwięków, efektów kreatywnych | Rozciąganie granularne. Ustawienia: `Rozmiar ziarna` i `Flux` (jak bardzo losowo zmienia się timing ziaren) |
| `Złożony` | Całych utworów i zmiksowanego materiału | Tryb ogólny dla całych miksów. Przy dużych rozciągnięciach może zmiękczać uderzenia perkusji |
| `Complex Pro` | Całych utworów, gdy je też transponujesz | Dodaje `Formanty` (ile charakteru głosu zostaje przy transpozycji) i `Obwiednia`. Tylko w widoku klipu |

## Wskazówki

- Zacznij od trybu pasującego do dźwięku. Jeśli wynik się rozmywa, spróbuj następnego z tabeli.
- Mała zmiana tempa (około 10 procent w obie strony) działa niemal w każdym trybie. Duże rozciągnięcia pokazują różnice.
- Dla pętli perkusyjnej przyspieszonej do dwukrotnej prędkości `Perkusja / transjenty` lub `Miary` sprawdza się lepiej niż `Ogólne`.
- `Re-Pitch` nie ma własnej transpozycji, bo jego wysokość podąża za prędkością.
- `Tekstura` i `Complex Pro` mają ustawienia `Classic` i `Zmierzony` dla starszego i nowszego zachowania. Projekt zapisany przed 0.1.30 zachowuje `Classic`. Nowa praca używa `Zmierzony`.

## Gdy tempo wychodzi o połowę mniejsze lub dwa razy większe

Detektor tempa może usłyszeć pętlę w połowie lub w dwukrotności jej prawdziwej prędkości: beat 140 BPM odczytany jako 70 BPM albo groove 85 BPM odczytany jako 170 BPM. Klip podąża wtedy za projektem w złym tempie, a jego uderzenia trafiają w co drugą linię siatki albo między linie.

- W `Analizuj sampel` (`Narzędzia › Analizuj sampel...`) przyciski `÷2` i `×2` obok tempa dzielą lub podwajają odczyt, zanim go użyjesz.
- `Wykryj tempo` pyta o zakres tempa, w którym sample najpewniej jest. Wybierz zakres z prawdziwym tempem albo wpisz tempo.
- `Auto-warp` najpierw bierze tempo zapisane w nazwie pliku, np. `loop 140 bpm`. Bez niego pętla do minuty jest czytana jako 1, 2, 4, 8 lub więcej uderzeń — liczba najbliższa tempu projektu. Ustaw więc tempo projektu blisko tempa pętli albo wpisz tempo w nazwę pliku, zanim go uruchomisz. Jeśli znaczniki nadal trafiają w co drugie uderzenie, cofnij `Ctrl+Z`, popraw tempo i uruchom ponownie.

## Tryby FL Studio i projekty

FL Studio wymienia więcej trybów rozciągania niż LYNX SHARE. W projekcie z FL Studio klip audio zachowuje nazwę swojego trybu i wraca do pliku `.flp` bez zmian, ale gra w najbliższym z trybów LYNX SHARE: ogólne jako `Ogólne`, perkusyjne lub transjentowe jako `Perkusja / transjenty`, mono lub mowy jako `Wokal / mono`. Tryby slice grają jak `Perkusja / transjenty`. Brzmienie nie będzie identyczne z własnym brzmieniem FL Studio, bo silnik jest inny.

Sety Live zachowują tryb warp i znaczniki warp każdego klipu przez import i eksport `.als`, zobacz [Przejście z Ableton Live](/wiki/coming-from-ableton/) i [Import projektów](/wiki/importing-projects/).

## Powiązane

- [Playlist](/wiki/playlist/)
- [Channel Rack](/wiki/channel-rack/)
- [Przejście z Ableton Live](/wiki/coming-from-ableton/)
