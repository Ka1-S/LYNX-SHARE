---
source: b10a71b4f9
review: machine-translated, native review due in 0.1.36 (round 193a)
---
Każda klawiatura MIDI i każdy kontroler z padami działa z LYNX SHARE. Niektóre konfigurują się same. Pozostałe wymagają kilku kliknięć na gałkę lub przycisk.

## 1. Włącz go

1. Podłącz kontroler i otwórz `Opcje › Ustawienia MIDI...` (`F10`).
2. Zaznacz go w `Urządzenia wejściowe`. Jeśli nie ma go na liście, kliknij `Odśwież listę urządzeń`.
3. Naciśnij klawisz. Zabrzmi kanał zaznaczony w [Channel Rack](/wiki/channel-rack/).

Kontroler często pokazuje dwa porty lub więcej. Pierwszy zwykle przesyła klawisze i pady. Drugi, często z `DAW`, `MCU` lub `MIDIIN2` w nazwie, przesyła przyciski transportu, suwaki i podświetlenie. Zaznacz oba.

## 2. Sprawdź, czy konfiguruje się sam

Spójrz na `Typ kontrolera` obok każdego portu.

- Nazwa profilu w nawiasie: przyciski, suwaki, gałki, pady i podświetlenie są skonfigurowane. Przejdź do kroku 5.
- `Kontroler ogólny`: twój kontroler gra nuty. Połącz jego pozostałe elementy jak w krokach 3 i 4.

Te mają profil. Większość działa przez drugi port, a niektóre wymagają ustawienia na urządzeniu.

| Kontroler | Co zrobić najpierw |
|---|---|
| Arturia MiniLab 3 | Włącz jego port `MiniLab 3 MCU` |
| Arturia KeyLab Essential mk3 | W MIDI Control Center firmy Arturia ustaw tryb DAW na Mackie Control i włącz port `MCU/HUI` |
| Novation Launchkey MK3 | Zaznacz jego drugi port (`DAW`) |
| Akai APC Key 25 mk2 | Zaznacz jego drugi port |
| Akai Fire | Nic. Jeśli nie zostanie rozpoznany po nazwie, wybierz `Akai Fire` ręcznie |
| Korg nanoKONTROL2 | Uruchom go w trybie Mackie Control, a potem wybierz jego typ ręcznie |
| Inny kontroler z trybem Mackie Control | Przełącz go na ten tryb. Jeśli nie zostanie rozpoznany po nazwie, wybierz `Mackie Control Universal` ręcznie |

Profile powstały na podstawie dokumentów producentów. Nie były jeszcze sprawdzone na prawdziwym urządzeniu, więc [daj nam znać](https://github.com/Ka1-S/LYNX-SHARE/issues), jak działa twoje.

Akai MPK mini nie ma jeszcze profilu. Połącz go jak w krokach 3 i 4.

## 3. Połącz gałkę lub suwak

1. Kliknij prawym przyciskiem gałkę lub suwak w LYNX SHARE.
2. Wybierz `Szybkie powiązanie: porusz gałką na kontrolerze (LYNX)`.
3. Porusz gałką lub suwakiem na kontrolerze. Element jest połączony, a połączenie zapisuje się z projektem.

W przypadku gałek instrumentu otwórz instrument i zrób to samo z każdą gałką.

## 4. Połącz odtwarzanie, stop, nagrywanie i klipy

1. Wybierz `Opcje › Tryb przypisywania MIDI`. W [układzie Clip-launch](/wiki/layouts/) naciśnij `Ctrl+M`.
2. Wszystko, co można zmapować, jest zabarwione. Kliknij odtwarzanie, stop lub nagrywanie. W układzie Clip-launch możesz też kliknąć klip, scenę lub `Nagrywanie sesji`.
3. Naciśnij przycisk lub pad na kontrolerze.
4. Wyłącz `Tryb przypisywania MIDI` w ten sam sposób. Mapowania już działają.

Jeśli przyciski transportu twojej klawiatury mogą wysyłać MMC (MIDI Machine Control), wybierz to na klawiaturze, z numerem urządzenia 127 (wszystkie) lub 0. Odtwarzanie, stop i nagrywanie działają wtedy bez łączenia, a przewijanie w tył i w przód przesuwa o jeden takt. Naciśnięcie, które przychodzi zarówno jako MMC, jak i jako zmapowana nuta, liczy się raz. Przełącznik to `Odtwarzanie, stop i nagrywanie przyciskami MMC (LYNX)` w ustawieniach MIDI, domyślnie włączony.

## 5. Graj klipy z padów

Wybierz `Widok › Układ › Uruchamianie klipów (Ableton Live)`, aby zobaczyć siatkę klipów. Na Akai APC Key 25 mk2, Akai Fire lub Novation Launchkey MK3 pady pokazują jej część. Na każdym innym kontrolerze zmapuj wybrane pady jak w kroku 4.

| | Akai APC Key 25 mk2 | Novation Launchkey MK3 |
|---|---|---|
| Przełącz pady z kroków na klipy | Shift + Play | Device Lock |
| Zagraj klip lub nagraj do pustego slotu uzbrojonej ścieżki | Jego pad | Jego pad |
| Zagraj scenę | Scene Launch, jeden przycisk na rząd | Przycisk `>` gra górny rząd |
| Zatrzymaj | Przycisk ścieżki lub Stop All Clips | Stop / Solo / Mute zatrzymuje wszystkie klipy |
| Przejdź do innych ścieżek i scen | Shift + przyciski ścieżek od 1 do 4 | Przyciski ścieżek i scen |

Podświetlony pad zawiera klip. Świeci na zielono, gdy klip gra, miga, gdy klip czeka na swoją kolej, i świeci na czerwono, gdy nagrywa.

## 6. Używanie Akai Fire

Cztery przyciski trybu wybierają, co robią 64 pady.

| Tryb | Pady |
|---|---|
| STEP | Rząd to kanał, a pad to krok. Naciśnij, aby go wstawić, naciśnij ponownie, aby go usunąć |
| NOTE | Grają wybrany kanał jak klawisze fortepianu albo z kwartą na rząd. Aby to zmienić, naciśnij SELECT, a potem nim obróć |
| DRUM | Grają pady FPC, kawałki slicera albo, po naciśnięciu SELECT, jeden pad na kanał |
| PERFORM | Grają klipy z ekranu: siatkę klipów w układzie z uruchamianiem klipów albo Playlistę w trybie performance |

- Obracaj SELECT, aby przechodzić między rzędami. Przyciski GRID przechodzą między krokami, oktawami lub klipami.
- Przytrzymaj pad kroku i obróć gałkę, aby zmienić ten krok: jego velocity, panoramę, Mod X lub Mod Y. SELECT nadal przesuwa rzędy, gdy trzymasz pad.
- Przycisk obok gałek wybiera, czym sterują: kanałem, ścieżką miksera albo instrumentem. User 1 to regulatory instrumentu od 1 do 4, User 2 od 5 do 8. Gałka połączona ręcznie działa według twojego połączenia we wszystkich czterech przypadkach.
- Gdy na ekranie nie ma klipów, pady PERFORM pozostają zgaszone.

Akai nie publikuje mapy MIDI dla Fire, więc profil opiera się na [opisie SEGGER](https://blog.segger.com/decoding-the-akai-fire-part-1/). On też nie był jeszcze sprawdzony na prawdziwym urządzeniu. Mały wyświetlacz na razie nie jest używany.

## Jeśli nic się nie dzieje

- W systemie Windows wielu kontrolerów może używać tylko jeden program naraz. Zamknij inne programy muzyczne i aplikację producenta, a potem kliknij `Odśwież listę urządzeń`.
- Podświetlenie nie działa: przeczytaj wiersz obok `Typ kontrolera`. Podaje port, do którego wysyłane jest podświetlenie.
- Gałka lub suwak z profilu na początku nic nie robi: przejmuje kontrolę, gdy dojdzie do wartości na ekranie, żeby nic nie skoczyło. Element połączony ręcznie zmienia wartość od razu. Włącz `Pickup (tryb przejęcia)` w ustawieniach MIDI, aby też czekał.

Coś nie działa na twoim? [Daj nam znać](https://github.com/Ka1-S/LYNX-SHARE/issues).

## Powiązane

- [Kontrolery MIDI](/wiki/midi-controllers/)
- [Układy](/wiki/layouts/)
- [Nagrywanie](/wiki/recording/)
- [Granie na syntezatorze sprzętowym](/wiki/hardware-synth/)
