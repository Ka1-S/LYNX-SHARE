---
source: 8bdc0bcf95
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![Okno Nagrywanie pyta, co nagrywać: audio, nuty i automatykę, wszystko albo audio do edytora audio](/assets/img/wiki/record-dialog.webp)

Przycisk nagrywania w transporcie albo klawisz `R` włącza nagrywanie. Za pierwszym razem okno pyta, co chcesz nagrywać. Audio trafia do [Playlisty](/wiki/playlist/) jako klipy audio. Nuty trafiają do bieżącego patternu. Elementy, którymi poruszasz, stają się automatyką.

## Nagraj mikrofon lub instrument

1. Otwórz `Opcje › Ustawienia audio...` i wybierz urządzenie wejściowe.
2. Otwórz [Mixer](/wiki/mixer/) (`F9`) i zaznacz pusty insert.
3. Kliknij pole wejścia nad slotami efektów insertu i wybierz wejście. Pary stereo są na początku, pojedyncze kanały są oznaczone `(mono)`.
4. Kliknij przycisk uzbrojenia nagrywania obok pola wejścia albo kropkę w rzędzie ikon pod paskiem insertu.
5. Naciśnij `R` i wybierz `Audio do Playlisty jako klip audio`.
6. Naciśnij odtwarzanie, jeśli samo się nie zaczęło, i graj.
7. Naciśnij stop. Ujęcie to klip audio na Playliście.

`Shift+R` robi kroki od 4 do 6 jednym klawiszem: uzbraja zaznaczony insert, nagrywa tylko audio i uruchamia odtwarzanie. Naciśnij go ponownie, żeby zatrzymać.

Uzbrojony insert nie potrzebuje wejścia. Bez niego nagrywa audio kierowane do niego (sample, instrumenty, inne inserty) w punkcie wybranym w menu pola wejścia, domyślnie `Po EQ`, więc możesz zgrać insert do klipu, słuchając go. Gdy ma też wejście, nagranie zawiera wejście i kierowane audio razem, jak w FL Studio.

Gdy wybierasz wejście dla insertu, który nagrywa więcej niż to wejście (nagrywane są też inne kanały wysyłające do niego), LYNX SHARE pyta, tak jak FL Studio, czy przełączyć na `Tylko wejście zewnętrzne`. Odpowiedz `Tak`, aby nagrać samo wejście na tym insercie.

## Nagrywanie audio jednym kliknięciem

`Narzędzia › Nagrywanie audio jednym kliknięciem` rozpoczyna ujęcie w jednym kroku, jak w FL Studio. Działa na wybranym insercie miksera. Gdy wybrany jest Master albo nic, bierze pierwszy insert z wejściem, a w razie braku wolny insert.

| Polecenie | Co robi |
|---|---|
| `Do edytora/rejestratora audio Edison` | Umieszcza Edisona na insercie, ustawionego na nagrywanie od startu odtwarzania, i uruchamia odtwarzanie. Zobacz [Mixer](/wiki/mixer/) |
| `Do playlisty jako klip audio` | Przełącza na tryb Song, uzbraja insert, pyta o jego wejście, jeśli go nie ma, i uruchamia nagrywanie oraz odtwarzanie. Inserty już uzbrojone nagrywają tak, jak są |

## Co oferuje okno Nagrywanie

| Wybór | Co robi |
|---|---|
| `Audio do Playlisty jako klip audio` | Uzbraja zaznaczony insert miksera i pyta o jego wejście, jeśli go nie ma |
| `Nuty i automatyka` | Nagrywa nuty z klawiatury MIDI lub klawiatury komputera oraz elementy, którymi poruszasz |
| `Wszystko` | Nuty, automatykę i audio z uzbrojonych insertów |
| `Audio do edytora audio` | Nagrywa wejście do nowego edytora audio, gdy utwór gra |

Zaznacz `Nie pytaj więcej`, żeby zachować wybór. Potem kliknij przycisk nagrywania prawym przyciskiem, żeby zobaczyć filtr nagrywania: `Automatyka`, `Nuty`, `Audio`, `Klipy` oraz `Pytaj, co nagrywać, gdy zaczyna się nagrywanie`, który przywraca okno.

## Pole wejścia insertu

![Mixer z uzbrojonym insertem 3 i polem wejścia ustawionym na wejścia 1 i 2](/assets/img/wiki/mixer-input.webp)

| Ustawienie | Co robi |
|---|---|
| `Źródło wejścia audio` | Wejście urządzenia, które ten insert gra i nagrywa, albo `(brak)` |
| `Nagrywaj` | Skąd pobierane jest ujęcie: `Tylko wejście zewnętrzne`, `Wejście zewnętrzne i miksera`, `Po efektach`, `Po EQ`, `Po poziomie i panoramie` lub `Po ścieżce` |
| `Nagraj też suche wejście jako drugi take (LYNX)` | Zachowuje nieprzetworzone wejście obok przetworzonego ujęcia |
| `Odsłuch wejścia zewnętrznego` | `Wył.`, `Gdy uzbrojony`, `Auto (gdy uzbrojony, nie podczas odtwarzania)` albo `Wł.` |
| `Ochrona nagrywania (nie można uzbroić)` | Chroni insert przed przypadkowym uzbrojeniem |

## Nagrywanie nut

Nuty pochodzą z klawiatury MIDI, klawiatury komputera (`Ctrl+T`) lub klawiatury dotykowej i trafiają do zaznaczonych kanałów w bieżącym patternie. Zobacz [Kontrolery MIDI](/wiki/midi-controllers/).

- `Łącz nagrane nuty` (`Ctrl+B`) rozstrzyga między nakładaniem a zastępowaniem. Włączone: nowe nuty dołączają do nut patternu. Wyłączone: stare nuty nagrywanego kanału są czyszczone.
- `Kwantyzuj nagrane nuty do globalnego przyciągania` jest w opcjach nagrywania.
- `Wprowadzanie krokowe` (`Ctrl+E`) działa przy zatrzymaniu: każda zagrana nuta trafia do patternu o jeden krok przyciągania dalej. Jak w FL Studio, `Numpad *` pomija krok (pauza), a `Numpad /` cofa o jeden. Przytrzymaj nutę i naciskaj `Numpad *`, żeby za każdym razem wydłużyć ją o krok. Pedał sustain też pomija krok. Zobacz [Wprowadzanie krokowe](/wiki/piano-roll/#step-edit-enter-notes-one-by-one).
- `Przechwyć MIDI` (`Ctrl+Shift+Alt+R`) wstawia do patternu nuty, które właśnie zagrałeś, choć nagrywanie było wyłączone. Zobacz [Przechwyć to, co właśnie zagrałeś](#capture-what-you-just-played).
- Pedał sustain (CC 64) i pedał sostenuto (CC 66) przytrzymują grane nuty, a nagrana nuta trwa do chwili, gdy pedał się podnosi. Kanał Layer przekazuje pedał swoim kanałom. Gdy `Pedał steruje wyłączaniem nut` w `Opcje › Ustawienia MIDI...` jest wyłączone, pedał trafia do pluginów jako kontroler.
- W trybie Song nuty nagrane do klipu patternu dłuższego niż jego pattern zostają tam, gdzie je zagrałeś, a pattern rośnie. Ujęcie nie jest zawijane na pierwsze takty patternu. Przy włączonym `Rozciągnięte klipy patternów zapętlają swój pattern (LYNX)` do pętli trafiają tylko nuty zagrane w taktach, które już miały nuty.

Elementy poruszane podczas nagrywania są zapisywane jako klipy automatyki w trybie Song i jako zdarzenia patternu w trybie Pattern. Zobacz [Automatyka](/wiki/automation/).

## Opcje nagrywania

Opcje są w `Opcje › Nagrywanie` i w menu prawego przycisku przycisku nagrywania.

| Polecenie | Klawisz | Co robi |
|---|---|---|
| `Odliczanie` | `Ctrl+P` | Wyłączone, 1 takt, 2 takty lub 4 takty metronomu przed startem nagrywania. `Ctrl+P` przełącza między wyłączeniem a ostatnio wybraną długością. Wybór jest zachowywany po zamknięciu programu; nowa instalacja startuje z 1 taktem, jak FL Studio |
| `Metronom` | `Ctrl+M` | Klik podczas odtwarzania |
| `Czekaj na pierwszą nutę` | `Ctrl+I` | Nagrywanie czeka, aż zagrasz |
| `Nagrywanie w pętli` | brak | Nagrywanie zapętla się zamiast iść dalej |
| `Audio: punch in/out na regionie pętli` | brak | Gra przez region pętli i zachowuje tylko audio w jego wnętrzu |
| `Audio: pre-roll` i `post-roll` | brak | Wyłączone, 1, 2 lub 4 takty odtwarzane przed punch-in i po punch-out |
| `Nagrywanie uruchamia odtwarzanie` | brak | Włączenie nagrywania naciska też odtwarzanie |
| `Rozbrój inserty po zatrzymaniu nagrywania` | brak | Uzbrojone inserty są zwalniane po każdym ujęciu |

`Niska latencja podczas nagrywania` jest w menu prawego przycisku myszy przy przycisku nagrywania i w menu inserta Mixera w sekcji `Nagrywanie na dysk`. Domyślnie jest wyłączone. Gdy insert z wejściem jest uzbrojony albo jego monitoring ma wartość `Wł.`, efekty dodające latencję na drodze do Master są omijane. Zmienia to tylko to, co słyszysz: insert zachowuje wszystkie swoje efekty, gdy ujęcie jest pobierane po nich, na przykład przez `Po efektach`. Efekty wracają, gdy insert przestaje być uzbrojony.

`Wyrównuj nagrania do opóźnienia audio` (FL Studio: Latency compensation) jest w tym samym menu `Nagrywanie na dysk` i jest domyślnie włączone, jak w FL Studio. Przesuwa każde ujęcie wstecz o czas podróży w obie strony urządzenia audio, wartość `Precyzyjna korekta (próbki)` z ustawień audio i kompensację opóźnienia pluginów. Wyłącz je, aby zachować ujęcia tam, gdzie zostały nagrane.

`Narzędzia › Anuluj nagrywanie` wyrzuca to, co zapisał bieżący przebieg nagrywania (jego nuty, automatykę i ujęcia audio) i wyłącza nagrywanie. Odtwarzanie trwa dalej, a uzbrojone inserty zostają uzbrojone.

## Nagrywanie do slotów klipów

W [układzie Clip-launch](/wiki/layouts/) ujęcia mogą trafiać do siatki klipów zamiast na Playlistę, jak w Ableton Live.

- Uzbrój ścieżkę jej przyciskiem uzbrojenia w Mikserze sesji. Jej puste sloty pokazują wtedy okrągły przycisk nagrywania w miejscu kwadratu stop. Kliknij jeden, aby nagrywać do tego slotu.
- `Nagrywanie sesji` pod siatką nagrywa uzbrojone ścieżki do wybranej sceny. Gdy ich klipy grają, nowe nuty są do nich dodawane (overdub).
- `Stała długość nagrania` w menu pustego slotu kończy nagrywanie do slotu po 1 lub więcej taktach, a klip gra dalej. `Wył.` nagrywa, dopóki nie zatrzymasz.

## Nagrywanie w pętli i ujęcia

Przy włączonym `Nagrywanie w pętli` nagrywanie zapętla się nad regionem pętli w trybie Song albo nad patternem w trybie Pattern. Przy wyłączonym nagrywanie biegnie prosto dalej.

Każde przejście nagrywania audio w pętli ląduje na następnej wolnej ścieżce Playlisty, a ścieżki tworzą grupę. Decydują o tym dwa przełączniki w menu `Nagrywanie na dysk` Miksera, oba domyślnie włączone jak w FL Studio: `Grupuj nagrania z pętli` dodaje kolejne przejścia do grupy pierwszego przejścia, a `Automatycznie nazywaj ścieżki playlisty` nadaje im nazwę i kolor ścieżki pierwszego przejścia. Działają, gdy włączone jest `Automatycznie twórz klip audio`. `Łącz nagrane nuty` rozstrzyga, co gra po zatrzymaniu: wyłączone wycisza każde przejście, włączone gra wszystkie. Kliknij ścieżkę grupy prawym przyciskiem i wybierz `Utwórz comp z tych ujęć`, żeby złożyć jedno ujęcie z przejść. `Po nagrywaniu w pętli gra tylko ostatnie przejście` w opcjach nagrywania wraca do jednej ścieżki.

## Metronom i odliczanie

### Metronom

Przycisk metronomu na pasku narzędzi (albo `Ctrl+M`) klika na każdej mocnej i słabej części taktu, gdy utwór gra. Pierwsza część każdego taktu brzmi o dwa półtony wyżej.

Kliknij przycisk prawym przyciskiem, aby wybrać brzmienie: `Hi-hat`, `Tyknięcie`, `Bip`, `Cowbell` lub `Puls`. Jeśli FL Studio jest zainstalowane, używane są jego własne sample kliku; w przeciwnym razie LYNX SHARE gra dźwięki o tej samej długości i poziomie. Głośność ustawia się w `Opcje › Głośność metronomu`. Klik nigdy nie trafia do eksportu ani do bounce.

Aby wysłać klik tylko do słuchawek albo przez inny insert, otwórz `Opcje › Ustawienia audio...` i ustaw `Ścieżka metronomu` w sekcji Mixer. `---` to Master.

W układzie Clip-launch to samo menu ma też `Włączaj tylko podczas nagrywania`.

Nie ma jeszcze akcentu na poszczególnych miarach ani podziałów.

### Odliczanie

Odliczanie daje ci takty kliku przed startem nagrywania, żebyś poczuł tempo.

1. Kliknij przycisk odliczania albo kliknij go prawym przyciskiem i wybierz `1 takt`, `2 takty` lub `4 takty` (albo `Wył.`). `Ctrl+P` przełącza między wyłączeniem a ostatnio wybraną długością.
2. Naciśnij Record, potem Play.
3. Klik gra podczas odliczania, nawet gdy metronom jest wyłączony, a potem nagrywanie startuje dokładnie na następnym takcie. Odliczanie 1 takt przy 120 BPM w 4/4 to cztery kliknięcia i 2 sekundy.

Długość odliczania jest dokładna co do próbki, a ujęcie jest umieszczone dokładnie, więc nagrane audio leży na siatce.

### Łapanie wejścia za wcześnie

Często zaczynasz o włos za wcześnie. Przy włączonym łapaniu nuta zagrana tuż przed pierwszą miarą zostaje przesunięta na pierwszą miarę, zamiast wylądować przed początkiem utworu. Nuty zagrane podczas odliczania nie są wyrzucane.

Kliknij przycisk nagrywania prawym przyciskiem i otwórz `Nuty zagrane tuż przed startem trafiają na start`:

| Wybór | Nuta do tak odległa przed startem przesuwa się na start |
|---|---|
| `Wył. (zachowaj rzeczywisty czas)` | nic się nie przesuwa |
| `Nuta 1/32` | nuta 1/32 |
| `Nuta 1/16` | nuta 1/16 (domyślnie) |
| `Nuta 1/8` | nuta 1/8 |
| `Nuta 1/4` | ćwierćnuta |

Wcześniejsze nuty zostają na swoim prawdziwym miejscu. W trybie Song nuta zagrana przed startem utworu jest odrzucana. W trybie Pattern wcześniejsza nuta zajmuje miejsce w pętli patternu, tak jakby pattern grał wcześniej. Nuta trzymana przez start kończy się na końcu pętli. Łapanie dotyczy tylko nut, nie audio.

## Słyszenie siebie podczas nagrywania

Monitoring oznacza, że słyszysz wejście (mikrofon lub gitarę) przez głośniki albo słuchawki, gdy grasz. Używaj słuchawek, bo inaczej mikrofon usłyszy głośniki.

### Wybierz, kiedy to słyszysz

Każdy insert miksera ma ustawienie monitorowania. Kliknij prawym przyciskiem pole wejścia insertu w [Mixerze](/wiki/mixer/) i zajrzyj do `Odsłuch wejścia zewnętrznego`:

| Tryb | Słyszysz wejście |
|---|---|
| `Wył.` | nigdy |
| `Gdy uzbrojony` | gdy insert jest uzbrojony. To ustawienie domyślne dla nowych insertów |
| `Auto (gdy uzbrojony, nie podczas odtwarzania)` | gdy insert jest uzbrojony i nagrywasz albo jesteś zatrzymany, ale nie gdy utwór gra bez nagrywania |
| `Wł.` | zawsze |

Polecenie `Odsłuch wejścia wł./wył. (zaznaczona ścieżka miksera)` przełącza zaznaczony insert między `Wł.` a jego wcześniejszym trybem. Domyślnie nie ma skrótu; przypisz go w [Skrótach](/wiki/shortcuts/) albo uruchom z palety poleceń. Podpowiedź informuje o nowym trybie. Projekty zapisane, zanim `Gdy uzbrojony` stało się domyślne, zachowują ustawienie `Auto`.

Jeśli Master ma wejście i insert z tymi samymi kanałami też, usłyszysz wejście dwa razy. LYNX SHARE ostrzega cię, gdy tak ustawisz.

### Utrzymaj małe opóźnienie

To, co słyszysz, to wejście po przejściu przez efekty insertu. Efekty, które potrzebują czasu na działanie (niektóre kompresory, EQ liniowo-fazowe, pluginy patrzące w przód), dodają opóźnienie. Śpiewanie z takim opóźnieniem jest trudne.

Włącz `Niska latencja podczas nagrywania (pomija efekty dodające latencję na uzbrojonych lub odsłuchiwanych insertach)`. Jest w menu prawego przycisku przy przycisku nagrywania i w menu inserta Mixera w sekcji `Nagrywanie na dysk`. Domyślnie jest wyłączone. Gdy jest włączone:

- Uzbrojony insert, albo taki z monitoringiem `Wł.`, pomija efekty dodające latencję, więc słyszysz swoje wejście prawie bez opóźnienia.
- Pominięty efekt pokazuje bursztynową kontrolkę. Najedź na nią, a podpowiedź powie, ile milisekund dodaje.
- Efekty wracają, gdy rozbroisz insert.

To zmienia to, co słyszysz, a nie to, co jest nagrywane. Jeśli ujęcie jest pobierane po efektach (na przykład `Po efektach`), ujęcie nadal je zawiera.

Zmniejsz też rozmiar bufora w `Opcje › Ustawienia audio...` tak bardzo, jak pozwala twój komputer; zobacz [Ustawienia audio](/wiki/audio-setup/). Przełącznik niskiej latencji w LYNX SHARE to jeden globalny przełącznik, a nie flaga na każdej ścieżce jak w FL Studio.

## Punch i nagrywanie w pętli

### Punch in i out: popraw jedną frazę

Punch pozwala zastąpić jedną część ujęcia bez ruszania reszty. Odtwarzasz utwór, a zachowywane jest tylko audio wewnątrz regionu.

1. Ustaw region pętli na [Playliście](/wiki/playlist/) nad częścią do powtórzenia.
2. W menu prawego przycisku przy przycisku nagrywania włącz `Audio: punch in/out na regionie pętli (gra przez niego, zachowuje tylko region)`. Przycisk punch na pasku narzędzi robi to samo.
3. Opcjonalnie: ustaw `Audio: pre-roll (gra przed punch-in lub pozycją startową)` i `Audio: post-roll (gra po punch-out, potem się zatrzymuje)` na Off, 1, 2 lub 4 takty. Pre-roll pozwala usłyszeć muzykę, zanim wejdziesz.
4. Uzbrój insert, potem naciśnij Record i Play.

Utwór gra aż do regionu. Otrzymany klip audio to dokładnie region, ani próbki więcej, a nagrywanie zatrzymuje się samo po post-roll.

Punkty punch to końce regionu pętli; nie ma jeszcze osobnych znaczników punch.

Punch i nagrywanie w pętli działają razem: wykonaj punch na regionie pętli i włącz `Nagrywanie w pętli`, aby mieć kilka prób jednej frazy; zobacz [Nagrywanie w pętli i ujęcia](#loop-recording-and-takes). Przełącznik `Odliczanie` też obowiązuje; zobacz [Metronom i odliczanie](#click-and-count-in).

## Przechwyć to, co właśnie zagrałeś

Brzdąkasz na klawiaturze, grasz coś świetnego i zdajesz sobie sprawę, że nagrywanie było wyłączone. `Przechwyć MIDI` to odzyskuje. LYNX SHARE zapamiętuje grane nuty, więc nie przepadają.

Uruchom to pozycją `Przechwyć MIDI: nuty zagrane przed chwilą bez nagrywania do patternu` w menu prawego przycisku przy przycisku nagrywania albo naciśnij `Ctrl+Shift+Alt+R`. Działa z klawiaturą MIDI, klawiaturą komputera i klawiaturą dotykową.

### Dokąd trafiają nuty

| Układ | Nuty trafiają do |
|---|---|
| Tryb Pattern i Song | bieżącego patternu, tam gdzie je zagrałeś |
| [Układ Clip-launch](/wiki/layouts/) z widoczną siatką klipów | uzbrojonej ścieżki (albo zaznaczonej ścieżki siatki, jeśli żadna nie jest uzbrojona). Jeśli ta ścieżka gra klip, nuty są do niego dodawane. W przeciwnym razie nowy klip startuje w slocie wybranej sceny i od razu się uruchamia |

Podpowiedź mówi, ile nut przechwycono, albo `nothing to capture (play some notes first, without recording)`. Jedno `Ctrl+Z` cofa całe przechwycenie.

### Tempo w siatce klipów

Jeśli transport jest zatrzymany, gdy przechwytujesz w siatce klipów, LYNX SHARE odczytuje tempo z zagranej frazy, jak Ableton Live. Potrzebuje co najmniej trzech nut; przy mniejszej liczbie tempo projektu zostaje. W trybie Pattern i Song tempo nigdy się nie zmienia.

### Warto wiedzieć

- `Przechwyć automatykę` (w tym samym menu) robi to samo z ruchami pokręteł i suwaków, które właśnie wykonałeś: stają się automatyką.

## Comp najlepszego ujęcia

Comping oznacza złożenie jednego dobrego wykonania z kilku ujęć. Śpiewasz zwrotkę cztery razy, a potem zachowujesz najlepszą linię z każdego przejścia. LYNX SHARE robi to za pomocą ścieżek ujęć, a wynik jest zwykłą ścieżką audio.

### Ułóż ujęcia na ścieżkach

Nagrywaj z włączonym `Nagrywanie w pętli` (zobacz [Nagrywanie w pętli i ujęcia](#loop-recording-and-takes)). Każde przejście ląduje na własnej ścieżce Playlisty, a ścieżki tworzą grupę. Kliknij jedną z nich prawym przyciskiem i wybierz `Utwórz comp z tych ujęć`.

Nad grupą pojawia się nowa ścieżka comp. Na początek gra ostatnie przejście. Ścieżki grupy stają się ścieżkami ujęć, nazwanymi na przykład `Vocal (take 1)`, `Vocal (take 2)`, i są wyciszone: gra tylko ścieżka comp. Polecenie jest szare, gdy grupa nie ma audio albo ma już comp.

### Wybieraj fragmenty: dwa sposoby

Użyj tego, który wolisz. Oba robią to samo.

- **Przeciągnięcie.** Przeciągnij po korpusie klipu na ścieżce ujęcia, po części, która ci się podoba. Zakres jest pokazany podczas przeciągania i trafia na ścieżkę comp, gdy puścisz. Przytrzymaj `Alt`, aby przeciągać bez przyciągania. Krawędzie klipu i `Ctrl` zachowują swoje zwykłe zadania (zmiana rozmiaru, kopiowanie).
- **Zaznacz, potem wyślij.** Zrób zaznaczenie czasu na Playliście, kliknij prawym przyciskiem ścieżkę ujęcia i wybierz `Wyślij zaznaczenie czasu do compu`. Zaznaczony czas trafia do comp, niezależnie od tego, który klip ze ścieżki klikniesz.

Przeciągnięcie po fragmencie ścieżki, na którym to ujęcie nie ma klipu audio, czyści comp w tym miejscu. Każde przeciągnięcie to jeden krok cofania, więc `Ctrl+Z` cofa nieudany wybór.

### Połączenia bez trzasków

Tam, gdzie comp przełącza się z jednego ujęcia na drugie, oba fragmenty nakładają się na 5 ms z crossfade o stałej mocy (oba wzmocnienia podążają za sinusem i cosinusem), więc nie ma trzasku. Jeśli ujęcie nie ma audio za miejscem przełączenia, fade jest skracany, aby się zmieścić.

### Odsłuchaj jedno ujęcie

Każda ścieżka ujęcia ma mały przycisk odsłuchu po lewej stronie swojego wiersza. Kliknij go, a ta ścieżka gra zamiast comp. Kliknij ponownie, aby wrócić. Odsłuchiwać można tylko jedną ścieżkę naraz i nic się przez to nie zapisuje.

### Zakończ

Gdy jesteś zadowolony, kliknij prawym przyciskiem ścieżkę grupy i wybierz `Scal comp (zachowuje to, co gra, usuwa ścieżki ujęć)`. Ścieżka comp zachowuje swoje klipy, a ścieżki ujęć znikają. Do tego czasu możesz zmienić zdanie.

Fragmenty comp to zwykłe klipy audio, więc zapisują się w `.lynx` i `.flp` jak każdy inny klip. Zapis ścieżek ujęć z powrotem do `.als` nie jest jeszcze zrobiony, więc wyeksportowany zestaw zawiera comp tylko jako klipy.

## Gdzie zapisywane są nagrania

- Zapisany projekt trzyma swoje ujęcia w `Audio/Recorded`, obok pliku projektu.
- Niezapisany projekt nagrywa do `LYNX/Recordings` w twoim folderze Muzyka.
- Ujęcia to pliki WAV z częstotliwością próbkowania urządzenia audio, 16-bit, 24-bit lub 32-bit float. Format (`Format pliku`) i nazwy ujęć ustawia się w `Nagrywanie` w `Opcje › Ustawienia audio...`.
- `Otwórz folder nagrań` jest w menu prawego przycisku przycisku nagrywania. `Plik › Usuń nieużywane nagrania i zapisz...` usuwa ujęcia, których projekt już nie używa.

## Warto wiedzieć

- Uzbrojony insert bez wejścia niczego nie nagrywa. LYNX SHARE ci o tym mówi i wskazuje pole wejścia.
- Nagrywanie odmawia startu, gdy na dysku jest mniej niż 30 sekund miejsca, i ostrzega poniżej 10 minut.
- `Opcje › Nagrywaj audio z wejścia` nagrywa pierwsze dwa kanały wejścia do nowego insertu, gdy nic nie jest uzbrojone.
- W macOS system prosi o dostęp do mikrofonu przy pierwszym nagrywaniu.
- Jeśli LYNX SHARE zamknie się w trakcie nagrywania, przy następnym starcie program proponuje umieszczenie odzyskanych ujęć na Playliście.

## Powiązane

- [Ustawienia audio](/wiki/audio-setup/)
- [Mixer](/wiki/mixer/)
- [Automatyka](/wiki/automation/)
- [Kontrolery MIDI](/wiki/midi-controllers/)
- [Rozwiązywanie problemów](/wiki/troubleshooting/)
- [Graj na sprzętowym syntezatorze](/wiki/hardware-synth/)
- [Wskazówki dotyczące wydajności](/wiki/performance-tips/)
