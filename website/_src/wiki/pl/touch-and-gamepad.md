---
source: cf4365cd92
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Dwa dodatki LYNX SHARE pozwalają grać w aplikacji bez myszy i klawiatury. Oba są wyłączone, dopóki ich nie włączysz, i można je zignorować bez żadnego kosztu.

## Ekran dotykowy

Tryb dotykowy jest stworzony dla laptopów i tabletów z ekranem dotykowym. Mysz działa nadal jak dotąd.

1. Gdy LYNX SHARE po raz pierwszy zobaczy palec, proponuje `Włącz tryb dotykowy`. Możesz też użyć `Widok › Tryb dotykowy` w układzie Simple albo przełącznika w `Opcje › Dodatki LYNX...`.
2. Używaj palców.

| Gest | Co robi |
|---|---|
| Dotknięcie | Klik |
| Przeciągnięcie | Przeciągnięcie myszą. Palec może się przesunąć o około 10 pikseli i nadal liczyć się jako dotknięcie |
| Długie przytrzymanie (około pół sekundy) | Prawy klik w tym miejscu: menu tego, co jest pod twoim palcem. Działa w każdym układzie |
| Długie przytrzymanie na pokrętle | Otwiera okienko wartości z przyciskami `-` i `+` |
| Dwa palce poruszające się razem | Przewijają oś czasu i edytor |
| Szczypnięcie | Powiększa oś czasu i edytor |

W [układzie Simple](/wiki/simple-layout/) tryb dotykowy powiększa też kontrolki do rozmiaru palca (tak samo jak `Duże kontrolki (rozmiar dotykowy)` w menu `Widok`). Przewijanie dwoma palcami i szczypnięcie działają tylko w układzie Simple. W pozostałych układach masz dotknięcie, przeciągnięcie i długie przytrzymanie.

O graniu nut palcem przeczytasz przy klawiaturze dotykowej w [Kontrolerach MIDI](/wiki/midi-controllers/).

## Kontroler do gier

Kontroler do gier steruje transportem i można go powiązać z dowolną kontrolką. Działa w Windows i Linuksie z kontrolerami w stylu Xbox. W macOS po zaznaczeniu pojawia się `Kontrolery do gier nie są jeszcze obsługiwane w tym systemie. Zamiast tego użyj kontrolera MIDI.`

1. Podłącz kontroler.
2. Otwórz `Opcje › Ustawienia MIDI...` (`F10`) i zaznacz `Używaj kontrolera do gier`.
3. LYNX SHARE pokazuje `Kontroler do gier podłączony`. Pokazuje `Kontroler do gier odłączony`, gdy go odłączysz.

### Domyślna mapa

| Element | Co robi |
|---|---|
| `A` | Play / stop |
| `B` | Nagrywanie |
| `X` | Cofnij |
| `Y` | Metronom |
| D-pad w górę / w dół | Poprzednia ścieżka / następna ścieżka |
| D-pad w lewo / w prawo | Jeden takt wstecz / jeden takt naprzód |
| `LB` / `RB` | Poprzedni pattern / następny pattern |
| `Początek` | Okno eksportu |
| `Wstecz` (przytrzymany) | Pokazuje obrazek całej mapy |
| `LT` / `RT` | Głośność zaznaczonej ścieżki w dół / w górę, dopóki trzymane, 12 dB na sekundę przy pełnym wciśnięciu |
| Lewy drążek, w lewo i w prawo | Panorama zaznaczonej ścieżki |
| Prawy drążek | Wolny: powiąż go z dowolnym pokrętłem |

### Powiąż przycisk lub drążek z kontrolką

Każdy przycisk i drążek wysyła też kontroler MIDI na kanale 16. Przyciski wysyłają 127 po wciśnięciu i 0 po puszczeniu. Drążki i spusty wysyłają od 0 do 127, z drążkami wyśrodkowanymi na 64.

1. Kliknij pokrętło prawym przyciskiem i wybierz `Szybkie powiązanie: porusz gałką na kontrolerze (LYNX)`.
2. Poruszaj drążkiem lub naciśnij przycisk na kontrolerze.

Powiązanie działa jak każde inne [powiązanie kontrolera MIDI](/wiki/midi-controllers/). Używane kontrolery to od 102 do 115 dla 14 przycisków, 20 i 21 dla spustów oraz od 116 do 119 dla osi drążków.

## Powiązane

- [Układ Simple](/wiki/simple-layout/)
- [Kontrolery MIDI](/wiki/midi-controllers/)
- [Ustawienia](/wiki/settings/)
