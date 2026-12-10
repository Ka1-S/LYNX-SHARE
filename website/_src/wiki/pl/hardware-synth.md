---
source: 0bccef2fdb
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Kanał `MIDI Out` sam nie wydaje dźwięku. Wysyła MIDI do klawiszy, modułu syntezatora lub automatu perkusyjnego, które podłączasz do komputera. LYNX SHARE wysyła nuty w chwili, w której je usłyszysz, więc sprzęt zostaje w czasie z resztą utworu.

## Konfiguracja

1. Podłącz syntezator. Otwórz `Opcje › Ustawienia MIDI...` (`F10`). W sekcji `Urządzenia wyjściowe` powinno być widać twoje urządzenie. Jeśli go nie ma, kliknij `Odśwież listę urządzeń`. Strona pokazuje `Nie znaleziono urządzeń wyjściowych MIDI.`, gdy nic nie jest podłączone.
2. Nadaj urządzeniu numer `Port`, na przykład 1. Numer jest tylko nazwą, która łączy kanały z urządzeniami.
3. W [Channel Racku](/wiki/channel-rack/) kliknij pole `+ dodaj kanał` i dodaj `MIDI Out`. Jest w menu instrumentów pod `MIDI`.
4. Otwórz kanał. Ustaw jego `Port` na ten sam numer i wybierz kanał MIDI, na którym nasłuchuje twój syntezator (od 1 do 16).
5. Zapisz nuty dla kanału w [Piano Rollu](/wiki/piano-roll/) albo go zagraj. Syntezator je zagra.

Port może mieć kilka urządzeń, a na urządzeniu może grać kilka kanałów. Pluginy, których port wejścia MIDI ma ten sam numer, też grają ten kanał.

## Co wysyła kanał

Okno pokazuje 72 kontrolki na 8 stronach, po 9 pokręteł na stronie.

| Element | Co robi |
|---|---|
| Nuty | Note on i note off. `Mapuj kolor nuty na kanał MIDI` wysyła każdą nutę na kanale jej koloru |
| Patch i `Bank MSB / LSB` | Program change, opcjonalnie z wcześniejszym wyborem banku |
| Kontrolki | Każde pokrętło wysyła kontroler (CC), RPN, NRPN, channel aftertouch lub nutę. Kliknij pokrętło prawym przyciskiem i wybierz `Konfiguruj...`, żeby ustawić jego `Typ`, `Kontroler`, `Zakres` i `Wymuszony kanał` |
| `Wysyłaj panoramę, głośność i wysokość` | Własna panorama, głośność i wysokość kanału wychodzą jako CC 10, CC 7 i pitch bend |
| `Resetuj` | Wysyła all controllers off (CC 121) i resztę resetu |
| `Wyślij teraz wszystkie wartości kontrolek` | W menu `Opcje`. Wysyła jeszcze raz wartość każdej aktywnej kontrolki |

Pokrętła poruszają się z klipami automatyki i zdarzeniami patternu, jak każde inne pokrętło. `Presety` wczytuje i zapisuje zestaw kontrolek jako preset `.fst` FL Studio. Twoje własne presety są w `Moje presety`.

## Timing

LYNX SHARE wylicza, kiedy usłyszysz każdą nutę: początek bloku, plus bufor, plus opóźnienie wyjścia urządzenia audio, plus opóźnienie pluginów przed nią. W tym momencie wysyła komunikat. Jeśli dźwięk twojego syntezatora jest też odtwarzany przez urządzenie audio, oba zostają razem.

Nuty trzymane, gdy zatrzymasz odtwarzanie, są kończone, więc nic nie zawiesza się na stałe.

## Czego jeszcze nie ma

- Komunikaty SysEx nie są wysyłane do portów sprzętowych.
- W Linuksie komunikat może wyjść z kilkumilisekundowym opóźnieniem. Jest pewniejszy z ustawionym priorytetem czasu rzeczywistego, jak w [Ustawieniach audio](/wiki/audio-setup/).
- Nie ma połączonego instrumentu, który wysyła MIDI do syntezatora i sprowadza jego audio z powrotem z kompensacją opóźnienia. Podłącz audio syntezatora do wejścia i użyj go na insercie Mixera albo użyj [Hardware Insert](/wiki/hardware-outputs/).
- Tę ścieżkę przetestowano bez prawdziwego portu, z atrapą. Zgłoś, jeśli zawodzi z twoim urządzeniem.

Aby zsynchronizować też zegar syntezatora, zobacz [Synchronizacja ze sprzętem](/wiki/sync-with-hardware/).

## Powiązane

- [Synchronizacja ze sprzętem](/wiki/sync-with-hardware/)
- [Kontrolery MIDI](/wiki/midi-controllers/)
- [Channel Rack](/wiki/channel-rack/)
- [Wysyłanie do sprzętu zewnętrznego](/wiki/hardware-outputs/)
