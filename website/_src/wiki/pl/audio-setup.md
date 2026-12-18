---
source: 6da1c6e236
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![Strona Audio w oknie Ustawienia, z jeszcze niewybranym urządzeniem wyjściowym](/assets/img/wiki/settings-audio.webp)

Strona Audio w oknie Ustawienia określa, dokąd idzie dźwięk i skąd pochodzą nagrania. Otworzysz ją przez `Opcje › Ustawienia audio...`. Kreator konfiguracji (`Opcje › Kreator konfiguracji (język, audio, foldery pluginów)...`) też testuje wyjście audio.

## Uruchom dźwięk

1. Otwórz `Opcje › Ustawienia audio...`.
2. Wybierz `Sterownik`. Notatka pod polem mówi, do czego ten sterownik się nadaje.
3. Wybierz `Urządzenie wyjściowe`.
4. Kliknij `Odtwórz dźwięk testowy`.
5. Zajrzyj do sekcji `Stan`. Pokazuje działający sterownik, częstotliwość próbkowania i latencję wyjścia albo komunikat `Żadne urządzenie audio nie jest otwarte: wybierz urządzenie wyjściowe.`

## Sterowniki

Pole `Sterownik` zawiera typy sterowników twojego systemu.

| System | Sterownik | Co robi |
|---|---|---|
| Windows | Windows Audio (shared) | Inne programy zachowują dźwięk. Windows miksuje wszystkie programy w stałych odstępach, więc bufor nie może być mniejszy niż ten odstęp |
| Windows | Windows Audio (shared, low-latency period) | Też współdzielony, ale prosi Windows o krótszy okres miksowania. Obsługują go tylko niektóre sterowniki |
| Windows | Windows Audio (exclusive, lowest latency) | LYNX SHARE używa urządzenia sam. Inne programy milkną, gdy gra |
| Windows | DirectSound (legacy) | Stara ścieżka audio Windows z dużą latencją. Na wypadek, gdy inne zawodzą |
| Windows | ASIO | Sterowniki o niskiej latencji. Sterownik ASIO producenta działa z jego własnym urządzeniem |
| Windows | LYNX ASIO (built in) | Własny sterownik ASIO LYNX SHARE, dla każdego urządzenia, do odtwarzania i nagrywania. `Ustawienia sterownika...` wybiera tryb współdzielony lub wyłączny oraz urządzenia |
| macOS | Core Audio | Systemowe audio, współdzielone z innymi programami |
| Linux | PipeWire (native) | LYNX SHARE rozmawia bezpośrednio z PipeWire. `System default` podąża za wyjściem wybranym w systemowych ustawieniach dźwięku |
| Linux | JACK / PipeWire | Dla działającego serwera JACK albo PipeWire z `pipewire-jack` |
| Linux | ALSA | Rozmawia z kartą dźwiękową. `default` lub `pipewire` współdzielą urządzenie, urządzenie `hw:` oddaje kartę wyłącznie LYNX SHARE |

W Linuksie przy pierwszym uruchomieniu otwiera się pierwszy z PipeWire, JACK i ALSA, który ma urządzenia. Zapisany wybór zostaje.

`JACK / PipeWire` wymaga działającego serwera JACK (jackd lub jackdbus) albo PipeWire z `pipewire-jack`. Wybierz `ALSA` i urządzenie `hw:`, aby uzyskać najniższą latencję prosto do karty dźwiękowej. Poradnik dla Linuksa, [docs/LINUX.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/docs/LINUX.md), zawiera szczegóły: ustawienie priorytetu czasu rzeczywistego, uwagę o Flatpak (nie ma samodzielnego klienta JACK) i to, jak LYNX SHARE wygląda w narzędziach PipeWire.

## Ustawienia na stronie

| Ustawienie | Co robi |
|---|---|
| `Sterownik` | Typ sterownika, z tabeli powyżej |
| `Urządzenie wyjściowe` | Gdzie gra Master |
| `Urządzenie wejściowe` | Źródło nagrywania audio i wejść insertów Mixera. Domyślnie `(brak)` |
| `Próbkowanie` | Częstotliwości, które oferuje urządzenie |
| `Rozmiar bufora` | Rozmiary, które oferuje urządzenie, każdy z latencją w milisekundach. Mniejsze bufory szybciej reagują, gdy grasz. Większe dają procesorowi więcej luzu i mniej trzasków |
| `Ustawienia sterownika...` | Otwiera własne okno sterownika (sterowniki ASIO) |
| `Odtwórz dźwięk testowy` | Odtwarza dźwięk testowy przez urządzenie wyjściowe |
| `Nagrywaj audio z wejścia` | Nagrywa pierwsze dwa kanały wejścia do nowego insertu, gdy żaden insert nie jest uzbrojony |
| `Format pliku` | Nagrania to WAV 24-bit lub WAV 32-bit float, z częstotliwością próbkowania urządzenia |
| `Zmierz opóźnienie w obie strony` | Odtwarza 8 kliknięć z `Wyjście ping` do `Wejście ping` przez kabel lub pętlę zwrotną i mierzy opóźnienie, żeby ujęcia lądowały tam, gdzie je zagrałeś. Gdy kliknięcia wracają zbyt ciche (na przykład z prawie całkiem skręconego wyjścia słuchawkowego), przez 3 sekundy gra cichy szum i opóźnienie jest wyznaczane z niego |
| `Mierz ponownie przy każdym otwarciu urządzenia` | Dla pętli zwrotnej, która zostaje podłączona: opóźnienie w obie strony może się nieco zmieniać przy każdym starcie sterownika, więc pomiar jest powtarzany sekundę po otwarciu urządzenia. Domyślnie wyłączone, bo odtwarza kliknięcia na wyjściu ping |
| `Precyzyjna korekta (próbki)` | Przesuwa każde nowe ujęcie. Wartość dodatnia oznacza wcześniej na Playliście |
| `Ścieżka metronomu` | Ścieżka Mixera, przez którą gra metronom. `---` to Master. Klik nigdy nie trafia do eksportu |
| `Odtwarzaj obcięte nuty przy transporcie` | Odtwarza nuty, które przecinają pozycję startu |
| `Resetuj pluginy przy transporcie` | Czyści ogony efektów, gdy odtwarzanie rusza albo skacze |

## Render ahead

`Renderuj z wyprzedzeniem (mniej CPU przy małych buforach)` jest domyślnie włączone. Znajduje się w sekcji `CPU` strony Audio, obok `Smart disable` i opcji wielowątkowych. To dodatek LYNX SHARE, a nie ustawienie FL Studio.

Mały bufor jest dobry do grania, ale zostawia komputerowi bardzo mało czasu na każdy kawałek dźwięku. Ciężki projekt może wtedy trzaskać, mimo że jego średnie obciążenie jest niskie. Render ahead daje wolnym częściom więcej luzu.

Gdy jest włączone, części projektu, których nikt nie gra na żywo, są renderowane trochę wcześniej, w innym wątku, i trafiają do kolejki. Callback audio, czyli kod wywoływany przez urządzenie dźwiękowe, musi wtedy tylko odtworzyć część na żywo i domiksować to, co jest gotowe. Dźwięk jest identyczny co do bitu jak bez tego. Zmienia się tylko moment wykonania pracy.

Niektóre rzeczy zawsze zostają w czasie rzeczywistym, więc słyszysz je od razu:

- inserty z wejściem audio, wyjściem sprzętowym lub insertem sprzętowym oraz inserty, które nagrywają
- kanały, na których grasz: zaznaczone kanały, nuty z klawiatury MIDI, wszystko, co właśnie zagrałeś
- Master i wszystko, co zasilają części na żywo, na przykład wysyłki
- metronom i okna pluginów pokazujące mierniki na żywo

Reszta: zmianę wykonaną podczas odtwarzania słychać z lekkim spóźnieniem: ruch gałki, ruch suwaka, nutę edytowaną w patternie albo własne okno pluginu. Najwyżej około 25 ms. Gdy kręcisz gałką bez przerwy, opóźnienie kurczy się do około jednego bufora, a po jej puszczeniu wraca po ćwierć sekundy.

Zatrzymanie lub skakanie po utworze wyrzuca to, co zostało wyrenderowane z wyprzedzeniem. Eksporty offline nigdy nie używają render ahead.

Wyłącz to, jeśli chcesz, żeby edycja była słyszalna w tej samej chwili przy dużym buforze, albo jeśli chcesz sprawdzić coś na zwykłej ścieżce czasu rzeczywistego. Jeśli twój projekt już dobrze działa przy twoim rozmiarze bufora, różnicy nie zobaczysz.

Nie ma jeszcze oznaczenia na ekranie, które pokazuje, kiedy render ahead działa.

## Gdy nie ma dźwięku

- Najpierw spójrz na `Stan`. Jeśli żadne urządzenie nie jest otwarte, wybierz urządzenie wyjściowe.
- Spróbuj innego sterownika. W Windows `Windows Audio (współdzielony)` pozwala innym programom zachować dźwięk, a `DirectSound (przestarzały)` jest na wypadek, gdy inne zawodzą.
- Sprawdź suwak Master w [Mixerze](/wiki/mixer/) i pokrętło `MASTER` na pasku narzędzi.
- W trybie Pattern gra tylko bieżący pattern. Jeśli jest pusty, nic nie słychać. Naciśnij `L`, żeby przejść do trybu Song.
- W Linuksie, jeśli dźwięk się rwie, `Stan` pokazuje, czy wątek audio dostał priorytet czasu rzeczywistego. Rozwiązanie jest w [Rozwiązywaniu problemów](/wiki/troubleshooting/).

## Gdy urządzenie audio przestaje działać

Interfejs audio może zniknąć w środku sesji: kabel USB wypada, sterownik się restartuje albo system usuwa urządzenie. LYNX SHARE to obserwuje i nie zostawia cię w niepewności.

Co się dzieje:

1. LYNX SHARE pokazuje komunikat `The audio device {name} stopped` z nazwą urządzenia.
2. Jeśli nagrywałeś, nagrywanie się zatrzymuje, a ujęcie zostaje zachowane. Komunikat to mówi: `Recording stopped and the take is kept.` To, co dotarło do pliku, zanim urządzenie zniknęło, jest w ujęciu.
3. System może w międzyczasie przełączyć się na swoje domyślne wyjście. LYNX SHARE nie traktuje tego jako twojego wyboru.
4. Gdy urządzenie znów pojawi się na liście, LYNX SHARE otwiera je ponownie ze sterownikiem, częstotliwością próbkowania i rozmiarem bufora, które miało. Próbuje mniej więcej co 2 sekundy i rezygnuje po około 20 sekundach. Drugi komunikat brzmi `{name} is back: LYNX SHARE uses it again`.

Jeśli sam wybierzesz inne urządzenie w `Opcje › Ustawienia audio...`, gdy pierwszego nie ma, ten wybór zostaje. LYNX SHARE nie wraca sam.

Jeśli nie otworzy się samo:

- Sprawdź, czy urządzenie pokazuje się w `Urządzenie wyjściowe`. Wybierz je ponownie i kliknij `Odtwórz dźwięk testowy`.
- Spróbuj z innym kablem i portem USB, a potem `Odśwież listę urządzeń` na stronie MIDI dla sprzętu MIDI.
- Przy sterowniku, który wymaga restartu (na przykład po aktualizacji), wybierz urządzenie ponownie po restarcie sterownika lub komputera.

Urządzenia MIDI działają według tej samej zasady. Klawiatura, którą podłączysz później, pojawia się na liście `Urządzenia wejściowe` bez restartu.

Jeśli LYNX SHARE zakończy działanie podczas otwierania urządzenia, na przykład gdy sterownik się zawiesi, następne uruchomienie odnotuje to po komunikacie o nieoczekiwanym zakończeniu: `It stopped while the audio device {name} was opening, so LYNX SHARE started with the default device this time.` Wybierz urządzenie ponownie w `Opcje › Ustawienia audio...`, gdy jego sterownik działa. Więcej w [Rozwiązywaniu problemów](/wiki/troubleshooting/).

## Warto wiedzieć

- ASIO istnieje tylko w Windows.
- Przy `Windows Audio (współdzielony)` najmniejszy bufor to systemowy odstęp miksowania. Notatka pod polem `Sterownik` podaje wartość dla twojego urządzenia. Dla niższej latencji użyj trybu wyłącznego albo sterownika ASIO.
- Z PipeWire bufor sięga od 32 do 2048 próbek, a częstotliwość próbkowania od 44,1 do 192 kHz. Jeśli PipeWire zachowa własną częstotliwość, przesampluje strumień LYNX SHARE.
- Z PipeWire, gdy nazwane urządzenie zostanie odłączone, LYNX SHARE wraca do `System default` i zachowuje rozmiar bufora.
- Jeśli PipeWire otwiera urządzenie, ale nigdy nie prosi LYNX SHARE o dźwięk, po półtorej sekundy pojawia się komunikat. Dzieje się tak, gdy nie działa menedżer sesji (WirePlumber), który łączy strumienie. Uruchom go, na przykład poleceniem `systemctl --user start wireplumber`, albo wybierz ALSA.
- `Stan` pokazuje też obciążenie procesora przez audio i liczy zerwania dźwięku (niedobory bufora). Gdy wejście jest otwarte, pokazuje latencję wejścia i pełną pętlę (round trip): zmierzoną, jeśli `Zmierz opóźnienie w obie strony` ma wynik dla tej konfiguracji, a w przeciwnym razie wartości sterownika.
- Sterowniki często podają mniejsze opóźnienie, niż jest naprawdę. ASIO4ALL z interfejsem USB pomija około 4 ms, a `Windows Audio (współdzielony)` może pominąć dużo więcej. Bez pomiaru ujęcia lądują wtedy o tyle za późno. Zmierz opóźnienie w obie strony raz dla każdego sterownika, urządzenia, częstotliwości próbkowania i rozmiaru bufora, kablem lub pętlą zwrotną z wyjścia do wejścia. Bez pętli zwrotnej nic nie może go zmierzyć i używane są wartości sterownika.
- ASIO4ALL zapamiętuje wybór urządzeń osobno dla każdego programu. Jeśli LYNX SHARE milczy z ASIO4ALL, kliknij `Ustawienia sterownika...` i włącz tam swój interfejs.
- Aby na Macu nagrywać z jednego urządzenia i odtwarzać przez inne (na przykład mikrofon USB i wbudowane głośniki), połącz je w jedno w aplikacji Konfiguracja audio MIDI: "+" › "Utwórz urządzenie zagregowane", zaznacz oba urządzenia i włącz "Korekcję dryfu" dla tego, które nie jest źródłem zegara. Następnie wybierz urządzenie zagregowane jako `Urządzenie wyjściowe` i `Urządzenie wejściowe`. Dwa osobne urządzenia mają własne zegary i przy długim nagraniu rozjeżdżają się, co może dawać trzaski.
- Słuchawki i głośniki Bluetooth dodają własne opóźnienie, często od 100 do 300 ms, którego sterownik nie zgłasza, a wiele zestawów słuchawkowych przełącza się w tryb niskiej jakości, gdy ich mikrofon jest otwarty. Nagrywaj i graj na żywo przez słuchawki przewodowe lub wyjście interfejsu; do odsłuchu Bluetooth wystarczy.
- Sterowniki i urządzenia możesz wylistować bez otwierania okna. Zobacz `--devices` w [Wierszu poleceń](/wiki/command-line/).

## Jeśli przychodzisz z FL Studio: jego opcje bufora

Ustawienia audio FL Studio mają cztery przełączniki bufora. LYNX SHARE nie ma żadnego z nich, z tych powodów:

| FL Studio | W LYNX SHARE |
|---|---|
| `Mix in buffer switch` (ASIO) | Zawsze włączone: LYNX SHARE miksuje wewnątrz przełączenia bufora sterownika |
| `Triple buffer` (ASIO) | Użyj `Renderuj z wyprzedzeniem (mniej CPU przy małych buforach)` (domyślnie włączone) albo większego bufora. Oba sposoby zapobiegają trzaskom przy prawie pełnym obciążeniu procesora |
| `Use hardware buffer` (Primary Sound Driver) | Windows nie miksuje DirectSound sprzętowo od czasów Visty |
| `Use 32-bit buffer` (Primary Sound Driver) | `Windows Audio` i ASIO już działają w 32-bit float. `DirectSound (przestarzały)` zostaje 16-bitowy |

## Powiązane

- [Ustawienia](/wiki/settings/)
- [Nagrywanie](/wiki/recording/)
- [Kontrolery MIDI](/wiki/midi-controllers/)
- [Rozwiązywanie problemów](/wiki/troubleshooting/)
- [Wskazówki dotyczące wydajności](/wiki/performance-tips/)
- [Wysyłanie do sprzętu zewnętrznego](/wiki/hardware-outputs/)
