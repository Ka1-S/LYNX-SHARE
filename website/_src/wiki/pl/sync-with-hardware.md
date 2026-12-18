---
source: db58a76a31
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Synchronizacja utrzymuje dwa urządzenia w tym samym tempie i w tym samym miejscu utworu. LYNX SHARE może być liderem (wysyła) albo wykonawcą (odbiera zegar). Oba ustawienia są na stronie MIDI: `Opcje › Ustawienia MIDI...` lub `F10`.

## Bądź liderem: wysyłaj synchronizację

1. W sekcji `Urządzenia wyjściowe` znajdź swoje urządzenie. Kliknij `Odśwież listę urządzeń`, jeśli go brakuje.
2. Zaznacz `Wysyłaj synchronizację master`.
3. Wybierz, co wysyłać, w polu obok:

| Wybór | Co wysyła |
|---|---|
| `MIDI clock` | 24 impulsy na ćwierćnutę, ze Start, Continue, Stop i Song Position Pointer. Najlepszy dla automatów perkusyjnych, sekwenserów i sprzętu modularnego |
| `MTC 24 fps`, `MTC 25 fps` | MIDI Time Code w tempie filmowym lub PAL |
| `MTC 30 fps (non-drop)`, `MTC 30 fps (drop)` | MTC przy 30 klatkach na sekundę |
| `MTC 29.97 fps (non-drop)`, `MTC 29.97 fps (drop)` | MTC w tempie NTSC |

MTC wysyła czas utworu jako ćwierć-klatki, plus pełną klatkę, gdy pozycja skacze. Używaj go z rejestratorami w stylu taśmowym i z oprogramowaniem wideo. Do wszystkiego, co pracuje według tempa, używaj `MIDI clock`.

4. Naciśnij play. Drugie urządzenie startuje razem z LYNX SHARE.

`Przesunięcie (ms)` przesuwa synchronizację od -1000 do 1000 ms. Wartość dodatnia wysyła ją później, ujemna wcześniej. Użyj go, gdy sprzęt się spóźnia. Każde wyjście ma własne przesunięcie.

`Wysyłaj all notes off` wysyła komunikat all-notes-off do urządzenia, gdy LYNX SHARE startuje, i po eksporcie. Gdy skaczesz w nowe miejsce przy włączonym `Resetuj pluginy przy transporcie`, wysyła też all notes off na każdym kanale MIDI (CC 123), żeby żadna nuta się nie zawiesiła.

## Bądź wykonawcą: zegar zewnętrzny

W sekcji `Synchronizacja zewnętrzna` wybierz wejście w `Synchronizacja z zewnętrznym clockiem`. Wejście jest za ciebie włączane w `Urządzenia wejściowe`.

LYNX SHARE podąża wtedy za tempem zegara, Start, Continue, Stop i Song Position Pointer. Uśrednia tempo z kilku uderzeń, żeby nie skakało przy każdym małym drgnięciu timingu, i ignoruje zmiany poniżej 0,1 BPM. Jeśli odpływa od uderzenia, wraca małą zmianą prędkości. Duża różnica sprawia, że przeskakuje na właściwe miejsce.

`Przesunięcie synchronizacji zewnętrznej (milisekundy)` odtwarza LYNX SHARE później przy wartości dodatniej i wcześniej przy ujemnej. Wiersz poniżej pokazuje stan: `Brak clocka`, `Gotowe, brak clocka`, `Receiving clock ... BPM`, `Running: beat ..., ... BPM` lub `Clock jest za szybki!`.

## Warto wiedzieć

- Gdy nie przychodzi MIDI clock, LYNX SHARE podąża też za MIDI Time Code na tym samym wejściu: zaczyna od pozycji kodu czasowego, gra we własnym tempie projektu (MTC nie niesie tempa), trzyma się w granicach dwóch klatek i zatrzymuje się, gdy kod czasowy się zatrzyma. Wiersz poniżej pokazuje wtedy "Podąża za MIDI Time Code" i pozycję.
- Tempo ustawiane przez zegar nie zmienia rozmiaru klipów audio. Ustaw ostateczne tempo w projekcie, jeśli audio ma pasować.
- Możesz wysyłać synchronizację i jednocześnie grać nuty na syntezatorze sprzętowym. Zobacz [Granie na syntezatorze sprzętowym](/wiki/hardware-synth/).

## Powiązane

- [Kontrolery MIDI](/wiki/midi-controllers/)
- [Granie na syntezatorze sprzętowym](/wiki/hardware-synth/)
- [Ustawienia audio](/wiki/audio-setup/)
