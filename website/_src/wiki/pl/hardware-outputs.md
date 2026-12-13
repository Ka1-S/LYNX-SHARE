---
source: 5fd4d910c0
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Dwa narzędzia wyprowadzają dźwięk z LYNX SHARE do prawdziwego sprzętu. `Cel wyjścia audio` wysyła insert na wyjścia twojego interfejsu audio. `Hardware Insert` to efekt, który wysyła dźwięk na zewnątrz, odbiera go z powrotem i wyrównuje z resztą miksu.

Oba wymagają urządzenia audio z więcej niż jednym wyjściem lub wejściem. Wybierz je najpierw w [Ustawieniach audio](/wiki/audio-setup/).

## Wyślij insert na wyjście

1. Otwórz [Mixer](/wiki/mixer/) i zaznacz insert.
2. W panelu efektów kliknij pole wyjścia na dole. Jego menu ma nagłówek `Cel wyjścia audio`.
3. Otwórz `Wysyłaj na wyjście sprzętowe (opcjonalnie)`. Na Masterze nazywa się `Wyjście sprzętowe`.
4. Wybierz `Para stereo` albo pojedyncze wyjście w `Mono (jedno wyjście)`.

Insert nadal gra przez Master. Wyjście sprzętowe to dodatkowa kopia jego sygnału po suwaku. Jest opóźniona, tak żeby trzymać się w czasie z Masterem.

Dla pojedynczego wyjścia każdy kanał ma małe menu:

| Wybór | Co wychodzi |
|---|---|
| `Suma L + P (mono)` | Lewy i prawy zmiksowane. Dźwięk na środku zachowuje poziom |
| `Tylko lewa strona` | Lewa strona |
| `Tylko prawa strona` | Prawa strona |

`Wróć do samego Mastera` usuwa dodatkowe wyjście. Na Masterze `Wróć do domyślnego wyjścia` wraca do pierwszej pary, a `(brak)` wyłącza własne wyjście Mastera. Wybór, którego urządzenie nie ma, jest pokazany jako `(brak)`. Notatka pod listą przypomina, gdy twoje urządzenie ma tylko 2 wyjścia.

Użyj tego do miksów słuchawkowych, kontrolerów monitorów i zestawów koncertowych. `Plik › Eksportuj` może też zapisać je wszystkie do jednego pliku: w oknie eksportu ustaw `Kanały` na `Wyjścia sprzętowe, po jednym kanale (LYNX)`.

## Przepuść ścieżkę przez sprzęt zewnętrzny

`Hardware Insert` to dodatek LYNX SHARE. Dodaj go do slotu efektu jak każdy efekt.

| Element | Co robi |
|---|---|
| `Wyślij`, `Return` | Poziom wychodzący i wracający, 24 dB w obie strony |
| `Dry/wet` | `Dry/wet` w ustawieniu domyślnym wysyła tylko powrót. Zmniejsz je, aby domieszać oryginał |
| `Inwersja` | Odwraca fazę powrotu |
| `Wyjście`, `Output mono` | Wyjście urządzenia, do którego podłączony jest twój sprzęt, jako para lub mono |
| `Wejście`, `Input stereo` | Wejście urządzenia, którym wraca sygnał, jako para lub jeden kanał |
| `Ping` | Mierzy opóźnienie w obie strony |

Zrób to raz dla każdej konfiguracji:

1. Podłącz kablem wyjście do sprzętu i sprzęt z powrotem do wejścia.
2. Wybierz `Wyjście` i `Wejście`. Dopóki tego nie zrobisz, edytor mówi `Wybierz wyjście i wejście, do których podłączony jest sprzęt`.
3. Kliknij `Ping`. LYNX SHARE wysyła kilka kliknięć i nasłuchuje ich na powrocie. Okno pokazuje opóźnienie w obie strony w próbkach i milisekundach, a potem `Zmierzono: opóźnienie skompensowane`.

Opóźnienie w obie strony jest zgłaszane jako opóźnienie pluginu, więc pozostałe ścieżki są opóźniane o tyle samo i wszystko zostaje w czasie. Jeśli ping się nie powiedzie, okno mówi dlaczego: klik nie wrócił (sprawdź kabel i poziom powrotu), brakowało kliknięć albo opóźnienie nie było stabilne.

Jeśli zmienisz urządzenie audio lub rozmiar bufora, zmierzony czas przestaje pasować. LYNX SHARE pyta `Ping teraz` lub `Później`, gdy to zauważy, a insert pokazuje `Zmierzone dla innej konfiguracji audio`.

## Eksporty

Sprzęt nie może działać szybciej niż utwór, więc zwykły eksport przepuszcza suchy sygnał przez Hardware Insert, nadal opóźniony, aby zachować wyrównanie. Aby zachować powrót w pliku, zaznacz `Renderuj przez sprzęt w czasie rzeczywistym` w oknie eksportu. Eksport trwa wtedy tyle co utwór, a transportu nie wolno ruszać. Zobacz [Eksport](/wiki/exporting/).

## Powiązane

- [Mixer](/wiki/mixer/)
- [Ustawienia audio](/wiki/audio-setup/)
- [Nagrywanie](/wiki/recording/)
