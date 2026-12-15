---
source: e5e47ce72e
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Miernik na suwaku pokazuje, jak głośny jest dźwięk w jednej chwili. Aby ocenić cały utwór, potrzebujesz też wiedzieć, jak głośno brzmi on w czasie. LYNX SHARE ma jedno i drugie: mierniki szczytów w Mixerze i miernik głośności zgodny ze standardem, którego używają stacje nadawcze i serwisy streamingowe (ITU-R BS.1770-4, jak w EBU R 128).

## Pojęcia

| Nazwa | Co znaczy |
|---|---|
| Peak | Najwyższy poziom pojedynczej próbki. Pokazują go mierniki Mixera, z krótkim przytrzymaniem i czerwoną lampką przesterowania |
| True peak (dBTP) | Najwyższy poziom, jaki dźwięk osiąga między próbkami, znaleziony przy 4-krotnym oversamplingu. Może być wyższy niż peak próbki i to na nim może przesterować konwerter lub koder MP3 |
| LUFS | Jednostki głośności względem pełnej skali. Dźwięk jest ważony tak, jak słyszy go ucho, więc bas liczy się mniej. Wyżej (bliżej 0) znaczy głośniej |
| Momentary | Głośność z ostatnich 0,4 sekundy |
| Short-term (`S`) | Głośność z ostatnich 3 sekund |
| Integrated (`I`) | Głośność całego utworu od ostatniego resetu. Cisza i bardzo ciche fragmenty są pomijane |
| LRA | Zakres głośności: jak bardzo głośność zmienia się w utworze, w LU. Płaski popowy master ma mały zakres, miks filmowy duży |
| Korelacja | Jak bardzo zgadzają się lewa i prawa strona: +1 to mono, 0 to szeroko, poniżej 0 oznacza przeciwną fazę, a odtwarzanie mono gubi dźwięk |

## Mierz Master

1. Otwórz `Opcje › Mikser` i włącz `Miernik głośności obok Mastera (LYNX)`. Jest też w menu Mixera.
2. Odtwórz cały utwór, z Masterem poza czerwonym polem.
3. Odczytaj `S`, `I` i `TP` w panelu obok kanału Master. `S` to głośność krótkoterminowa, `I` głośność zintegrowana od ostatniego resetu, a `TP` true peak. Kliknij `Resetuj`, żeby zacząć od nowa.

Panel rysuje słupki z kreską w poprzek słupka dla głośności zintegrowanej. Wartość nic nie pokazuje, dopóki nie zmierzono dość dźwięku, dla wartości krótkoterminowej co najmniej 3 sekundy. Miernik jest domyślnie wyłączony i gdy jest wyłączony, nie zużywa CPU.

Menu `Widok` Mixera ma też `Wartości szczytowe pod miernikami (LYNX)`, które wypisuje najwyższy szczyt pod każdym kanałem, oraz `Paski korelacji (LYNX)`. `Alt+click` na mierniku czyści od razu wszystkie lampki przesterowania i przytrzymania szczytów.

## Pełny miernik w Apex Limiter

Kliknij `LUFS` w Apex Limiter, żeby zobaczyć głośność momentary, short-term i integrated, zakres głośności i peak. Pole `Docelowa głośność` rysuje linię na słupkach. Jego wybory to `-23 LUFS`, `-18 LUFS`, `-16 LUFS`, `-14 LUFS`, `-11 LUFS` i `-9 LUFS`. Przełącznik wybiera między peakiem próbki a true peakiem, a `Resetuj` zaczyna pomiar od nowa. Zobacz [Pluginy](/wiki/plugins/).

## Do czego dążyć

| Gdzie gra | Częsty cel |
|---|---|
| Serwisy streamingowe | Około -14 LUFS integrated. Wiele z nich ścisza głośniejsze utwory do mniej więcej tego poziomu |
| Nadawanie, TV i radio w Europie | -23 LUFS integrated (EBU R 128) |
| Głośne mastery klubowe lub do pobrania | Od -11 do -9 LUFS, co zostawia mało dynamiki |
| Każde z nich | True peak poniżej -1 dBTP, żeby przekonwertowany plik nie przesterował |

Cele to wskazówki, nie prawa. Serwisy się różnią i je zmieniają. Sprawdź ten, do którego dostarczasz. Niższa liczba nie oznacza gorszego utworu: jeśli celujesz za głośno, tracisz moc uderzenia, a serwis i tak to ścisza.

Aby osiągnąć cel, miksuj z uruchomionym miernikiem, a potem użyj limitera albo `Plik › Eksportuj › Mastering...` (`Ctrl+Alt+M`). Eksport Master oferuje `-9 LUFS`, `-11 LUFS`, `-14 LUFS`, `-16 LUFS` i `-23 LUFS`. Utrzymuje szczyty poniżej -1 dB true peak i mówi, co zrobił, na przykład `Mastered: -16 LUFS -> -14 LUFS, true peak -1.2 dBTP`.

## Powiązane

- [Mixer](/wiki/mixer/)
- [Eksport](/wiki/exporting/)
- [Podstawy miksowania](/learn/mixing-basics/)
