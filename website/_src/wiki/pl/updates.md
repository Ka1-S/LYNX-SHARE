---
source: 81cb31fc74
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
LYNX SHARE jest aktualizowany często. Potrafi powiedzieć ci, że wyszła nowa wersja, zainstalować ją i przywrócić poprzednią, jeśli nowa ci nie odpowiada. Nie ma w tym konta ani serwera LYNX: lista wersji pochodzi z publicznej strony wydań projektu na GitHubie.

## Jak działa sprawdzanie

Przy pierwszym uruchomieniu LYNX SHARE karta powitalna pokazuje `Sprawdzaj aktualizacje automatycznie`, zaznaczone. Nic nie jest sprawdzane, zanim odpowiesz na kartę. Potem, kilka sekund po każdym uruchomieniu, LYNX SHARE czyta listę wydań i porównuje najnowszy numer ze swoim. Lista jest przechowywana przez trzy godziny, więc sprawdzenie pyta najwyżej raz w tym czasie.

Gdy istnieje nowsza wersja, pasek pod paskiem narzędzi mówi `Dostępny jest LYNX SHARE <version>`. Ma `Co nowego`, przycisk `Aktualizuj` (albo `Pobierz...`, zobacz niżej), `Pomiń tę wersję` i przycisk zamknięcia, który ukrywa pasek do następnego uruchomienia. `Pomoc › Co nowego w tej wersji...` otwiera notatki do wydania na stronie.

Aby wyłączyć automatyczne sprawdzanie, otwórz `Opcje › Ustawienia ogólne...` i odznacz `Sprawdzaj aktualizacje automatycznie` w sekcji `Aktualizacje`. `Sprawdź teraz` tam oraz `Pomoc › Sprawdź aktualizacje...` sprawdzają w dowolnej chwili. Jeśli sprawdzenie się nie powiedzie, powiadomi cię o tym tylko ręczne; automatyczne milczy.

## Kanały

`Opcje › Ustawienia ogólne...` ma dwa kanały w sekcji `Aktualizacje`. `Stabilny (tylko wersje finalne)` oferuje tylko wersje finalne. `Beta (także wersje testowe)` oferuje też wersje testowe, które pojawiają się wcześniej i mogą mieć więcej błędów. Dopóki nie wybierzesz, wersja testowa korzysta z kanału Beta, a wersja finalna z kanału Stabilny. LYNX SHARE oferuje tylko wersję o wyższym numerze niż twoja. Kompilacja i jej własne wydanie to ta sama wersja, więc 0.1.34 nie dostaje oferty 0.1.34-beta.

## Co robi `Aktualizuj`

| Twoja kompilacja | Co się dzieje |
|---|---|
| Instalator Windows | Pobiera nowy instalator, prosi o zapisanie projektu, instaluje go i uruchamia się ponownie |
| Przenośny zip Windows | Od 0.1.36: pobiera nową wersję, prosi o zapisanie projektu, podmienia pliki programu i uruchamia się ponownie. Twoje własne pliki w folderze zostają. Jeśli w folderze nie można zapisywać, zip trafia do folderu Pobrane |
| macOS | Pobiera nową wersję, prosi o zapisanie projektu, podmienia aplikację i uruchamia się ponownie. Jeśli w folderze aplikacji nie można zapisywać, plik `.dmg` trafia do folderu Pobrane |
| Linux AppImage | Aktualizuje plik AppImage na miejscu, pobierając tylko to, co się zmieniło, gdy to możliwe |
| Linux `.tar.gz` | `Pobierz...` otwiera stronę wydania w przeglądarce |
| Microsoft Store | Aktualizuje ją Store. Ta kompilacja nie ma sprawdzania ani paska aktualizacji |

Każde pobranie jest sprawdzane z `SHA256SUMS.txt` swojego wydania, zanim zostanie użyte. Uszkodzony plik jest odrzucany. Po aktualizacji AppImage pasek proponuje `Usuń starą kopię...` i najpierw pyta.

## Wróć do poprzedniej wersji

`Pomoc › Wróć do <version>...` (także `Opcje › Ustawienia ogólne...`, `Aktualizacje`) instaluje wersję, którą miałeś przed ostatnią aktualizacją. Jeśli LYNX SHARE jej nie zna, pozycja brzmi `Wróć do poprzedniej wersji...` i wybiera najnowsze wydanie starsze niż twoje.

1. Wybierz pozycję. LYNX SHARE mówi, którą wersję zainstaluje.
2. Kliknij `Wróć`. Twój projekt jest najpierw zapisywany i otwierany ponownie po restarcie.
3. Uruchamia się starsza wersja. Automatyczne sprawdzanie nie oferuje od razu wersji, którą opuściłeś. `Pomoc › Sprawdź aktualizacje...` nadal ją oferuje.

Projekty zapisane nowszą wersją nadal otwierają się w starszej. LYNX SHARE mówi ci, gdy projekt pochodzi z nowszej wersji. Jeśli coś w nim nie jest tam znane, użyj `Plik › Zapisz kopię dla starszego LYNX...` przed powrotem (zobacz [Zapis, wersje i kopie zapasowe](/learn/save-backups/)).

## Offline

Z `LYNX_OFFLINE=1` lub opcją `--offline` nic nie jest sprawdzane ani pobierane. Zobacz [Prywatność i tryb offline](/wiki/privacy-offline/).

## Powiązane

- [Instalacja i aktualizacja](/wiki/install/)
- [Prywatność i tryb offline](/wiki/privacy-offline/)
- [Aktualizacje](/updates/)
- [Rozwiązywanie problemów](/wiki/troubleshooting/)
