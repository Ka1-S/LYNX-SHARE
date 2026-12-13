---
source: 6efa5a9d61
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
LYNX SHARE nie ma telemetrii, analityki, reklam, konta ani sprawdzania licencji. Prawie wszystko zostaje na twoim komputerze. Ta strona wylicza te nieliczne chwile, kiedy łączy się z siecią, i jak zatrzymać je wszystkie. Pełna polityka to [PRIVACY.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/PRIVACY.md).

## Z czym łączy się LYNX SHARE

| Co | Dokąd | Kiedy | Jak wyłączyć |
|---|---|---|---|
| Sprawdzanie aktualizacji | Publiczna lista wydań GitHuba | Kilka sekund po starcie, najwyżej co trzy godziny, i tylko jeśli zostawiłeś to włączone na karcie powitalnej | `Opcje › Ustawienia ogólne...`, odznacz `Sprawdzaj aktualizacje automatycznie` |
| Pobranie aktualizacji, `Go back to...` | Wydania projektu na GitHubie | Tylko gdy klikniesz | Nie klikaj |
| Raport o awarii | `lynx-share.com` | Tylko gdy klikniesz `Wyślij` albo wybrałeś `Zawsze wysyłaj` | `Opcje › Ustawienia ogólne...`, `Raporty o awariach`, `Nigdy nie wysyłaj` |
| Model stemów | Hugging Face | Raz, dopiero gdy wybierzesz `Wyodrębnij stemy z sampla` i zgodzisz się na pobranie. Twoje audio nie jest wysyłane | Nie zgadzaj się |
| Sesja na żywo | `relay.lynx-share.com` | Tylko gdy jesteś w sesji na żywo. Jest szyfrowana end-to-end, a przekaźnik nie może jej odczytać | Opuść sesję |

Paczka (`Wyślij projekt...`, `Scal partię...`) to plik i nie używa sieci. Opcja `Zdalne sterowanie` nasłuchuje tylko na twoim komputerze (`127.0.0.1`), a skan pluginów i sandbox są lokalne.

Linki w menu `Pomoc`, w oknie Support, w `Info o projekcie` i link do tłumaczeń otwierają przeglądarkę tylko wtedy, gdy je klikniesz. Połączenie nawiązuje wtedy przeglądarka, a nie LYNX SHARE.

Pluginy innych firm to inne programy. Mogą same sprawdzać licencje albo otwierać sklepy z presetami, także podczas skanowania. LYNX SHARE nie może tego zatrzymać od środka.

## Praca offline

Dla komputera bez sieci albo sandboxa pakującego ustaw tryb offline. Obowiązuje niezależnie od tego, co mówią ustawienia.

- Ustaw zmienną środowiskową `LYNX_OFFLINE=1` (działają też `true`, `yes` i `wł.`), albo
- uruchom program z `--offline`, na przykład `LYNX.exe --offline`.

Wtedy LYNX SHARE nie otwiera żadnego własnego połączenia sieciowego:

- sprawdzanie aktualizacji się nie uruchamia, a `Aktualizuj` i `Go back to...` informują, że program jest offline;
- `Rozpocznij sesję na żywo...` i `Dołącz do sesji na żywo...` są wyszarzone z adnotacją;
- raport o awarii nigdy nie jest wysyłany. Czeka w folderze ustawień i zostanie wysłany później, jeśli tryb będzie wyłączony i się zgodzisz;
- model stemów nie jest pobierany. Jeśli jest już zainstalowany, działa jak zwykle. Aby użyć go offline, skopiuj plik do folderu modeli.

`Wyślij projekt...` i `Scal partię...` nadal działają. Tryb nie zmienia żadnego ustawienia: bez zmiennej ta sama instalacja zachowuje się jak dawniej. Nie ma na to przełącznika w Ustawieniach. LYNX SHARE nie włącza go ani nie wyłącza za ciebie.

Bez tego trybu LYNX SHARE też startuje i w pełni działa bez sieci. Nic nie czeka na nią przy starcie, a nieudane sprawdzenie aktualizacji jest ciche.

## Powiązane

- [Aktualizacje, kanały i powrót do poprzedniej wersji](/wiki/updates/)
- [Sesje online](/wiki/online-sessions/)
- [Wiersz poleceń](/wiki/command-line/)
- [Wesprzyj projekt](/wiki/support/)
