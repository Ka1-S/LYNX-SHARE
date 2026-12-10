---
source: 55d17b6da5
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Remote API to mały lokalny interfejs dla skryptów, edytorów i innych programów. Dzięki niemu program na twoim komputerze może odczytać otwarty projekt, odtwarzać i zatrzymywać, zmieniać tempo oraz edytować patterny, kanały, pluginy i Playlist. Jest przeznaczony dla osób, które piszą własne narzędzia. Do robienia muzyki go nie potrzebujesz.

Jest domyślnie wyłączony i nie jest tym samym co [powiązania kontrolerów](/wiki/midi-controllers/), które łączą gałkę z kontrolerem MIDI.

## Włącz

1. Otwórz `Opcje › Ustawienia ogólne...`.
2. W sekcji `Zdalne sterowanie` zaznacz `Pozwól innym aplikacjom na tym komputerze sterować LYNX (zdalne API)`.
3. Wiersz pod spodem mówi `Zdalne sterowanie aktywne — lokalni klienci mogą odczytywać i edytować ten projekt.`

Odznacz pole, aby to zatrzymać. Nasłuchiwanie się wtedy zamyka, a plik, który pozwala programom je znaleźć, jest usuwany. Program, który uruchamia LYNX SHARE za ciebie, może zamiast tego ustawić `LYNX_CONTROL_ENABLED=1`.

## Co jest w tym bezpieczne

- Nasłuchuje tylko na `127.0.0.1`, czyli na twoim komputerze. Nic w sieci nie może się z nim połączyć. Zobacz [Prywatność i tryb offline](/wiki/privacy-offline/).
- Program musi udowodnić, że zna sekret, który LYNX SHARE zapisuje w prywatnym pliku w folderze ustawień (`control/connection.json`) przy każdym starcie nasłuchiwania. Tylko twój użytkownik może ten plik czytać. Traktuj go jak hasło: nigdy nie wklejaj go do czatu ani do promptu.
- Program, który edytuje projekt, musi podać, który projekt i którą rewizję odczytał. Jeśli w międzyczasie coś zmieniłeś, edycja jest odrzucana z kodem `changed` i nic nie jest zapisywane.
- Zmiany są odrzucane, gdy nagrywasz albo trzymasz mysz na elemencie sterującym. Większość edycji patternów, kanałów, pluginów i Playlisty wymaga też zatrzymanego odtwarzania.
- Każda przyjęta edycja to jeden krok w [historii cofania](/wiki/undo-history/), więc możesz ją cofnąć.

## Dla programistów

Pełny opis jest w [docs/REMOTE_CONTROL.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/docs/REMOTE_CONTROL.md): uzgadnianie, każda operacja, limity i kody błędów. `examples/remote_control.py` w kodzie źródłowym to klient używający tylko biblioteki standardowej Pythona. Domyślnie tylko odczytuje stan.

## Powiązane

- [Kontrolery MIDI](/wiki/midi-controllers/)
- [Ustawienia](/wiki/settings/)
- [Wiersz poleceń](/wiki/command-line/)
