---
source: d48e28015d
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![Strona Ogólne okna Ustawienia, z kartami stron na górze](/assets/img/wiki/settings-general.webp)

Okno Ustawienia ma dziewięć stron: MIDI, Audio, Ogólne, Pliki, Motyw, Projekt i Info w kolejności z FL Studio, a potem własne strony Ableton Link i Dodatki LYNX. Wersja z Downloaderem ma też stronę Downloader. Projekt i Info należą do otwartego projektu i są z nim zapisywane; pozostałe strony należą do programu. Każda strona ma własną pozycję na górze menu `Opcje`.

## Zmień ustawienie

1. Otwórz menu `Opcje` i wybierz stronę, na przykład `Ustawienia ogólne...`.
2. Kliknij inną kartę na górze, żeby przejść na inną stronę.
3. Zmień ustawienie. Działa od razu, z wyjątkiem języka i czcionki interfejsu, które działają po ponownym uruchomieniu LYNX SHARE.
4. Aby zacząć stronę od nowa, kliknij `Zresetuj tę stronę` na dole okna i potwierdź. `Cofnij` przywraca ją przez kilka sekund. To, co czyni ustawienia twoimi, zostaje: język i styl układu, urządzenia audio i MIDI, powiązania kontrolerów oraz zapisane presety motywów. Strony Projekt, Info i Pliki nie mają resetu.

`F10` otwiera stronę MIDI, a `F11` stronę Info.

## Audio

`Opcje › Ustawienia audio...`. Sterownik, urządzenia, częstotliwość próbkowania, rozmiar bufora i nagrywanie. Tę stronę opisuje [Ustawienia audio](/wiki/audio-setup/). W sekcji `Nagrywanie` pole `Format pliku` oferuje teraz także `WAV 16 bitów (częstotliwość próbkowania urządzenia)`.

## MIDI

![Strona MIDI: urządzenia wejściowe, urządzenia wyjściowe z synchronizacją master i synchronizacja zewnętrzna](/assets/img/wiki/settings-midi.webp)

`Opcje › Ustawienia MIDI...`

| Ustawienie | Co robi |
|---|---|
| Urządzenia wejściowe | Każde urządzenie można wyłączyć, ustawić na nasłuch jednego kanału MIDI i na granie stałym kanałem Channel Racku zamiast zaznaczonych |
| `Typ kontrolera` | Dla każdego urządzenia wejściowego: `Wykryj automatycznie`, `Kontroler ogólny` albo profil kontrolera, na przykład Mackie Control. Wiersz obok podaje port, który dostaje lampki i wyświetlacz |
| `Kontroler MPE` | Na końcu listy kanałów MIDI urządzenia. Każda nuta przychodzi z własnym bendem, barwą i naciskiem. Drugie pole ustawia kanały członkowskie |
| `Odśwież listę urządzeń` | Szuka urządzeń jeszcze raz i wczytuje ponownie twoje profile kontrolerów |
| `Folder profili kontrolerów` | Otwiera folder na własne profile kontrolerów (`*.lynxctl`) |
| `Wysyłaj synchronizację master` | Wysyła MIDI clock z Song Position Pointer albo MIDI Time Code do urządzenia wyjściowego. `Przesunięcie (ms)` wysyła go później lub wcześniej |
| `Wysyłaj all notes off` | Wysyła all notes off do urządzenia przy inicjacji i po eksporcie |
| `Synchronizacja z zewnętrznym clockiem` | LYNX SHARE podąża za zegarem MIDI wybranego wejścia: tempo, start, continue, stop i pozycja |
| `Velocity` | Dla nut z urządzeń MIDI: jak zagrane, miękka, twarda lub stała |
| `Kanał trybu performance` | Nuty na tym kanale uruchamiają klipy Playlisty w trybie performance |
| `Skok do znacznika utworu` | Nuty na tym kanale przenoszą utwór do znacznika zamiast grać |
| `Pickup (tryb przejęcia)` | Kontroler porusza parametr dopiero po dojściu do jego bieżącej wartości |
| `Pedał steruje wyłączaniem nut` | Domyślnie włączone: pedały sustain i sostenuto przytrzymują nuty. Po wyłączeniu pedał trafia do pluginów |
| `Używaj kontrolera do gier` | Kontroler do gier steruje transportem i można go powiązać jak kontroler MIDI. Domyślnie wyłączone |
| Powiązania | Powiązania kontrolerów tego projektu, potem globalne, z `Usuń powiązanie` i `Usuń wszystkie` |

## Ogólne

`Opcje › Ustawienia ogólne...`

| Ustawienie | Co robi |
|---|---|
| `Styl układu` | Układ Pattern (domyślnie), układ z uruchamianiem klipów albo układ prosty |
| `Domyślny szablon`, `Projekt przy starcie` | Szablon, który otwiera `Plik › Nowy`, i to, co otwiera się przy starcie: `Pusty projekt`, `Domyślny szablon` albo `Ostatnio używany projekt`. `Plik › Zapisz jako szablon...` dodaje twoje własne |
| `Klipy sesji z zestawów Live` | Dokąd trafiają klipy sesji z zaimportowanego setu Live: do siatki klipów albo na Playlistę po aranżacji |
| `Język`, `Czcionka interfejsu` | Zastosowane przy następnym uruchomieniu. Lista czcionek pokazuje każdą czcionkę jej własnym krojem |
| `Rozmiar interfejsu`, `Odstępy w menu` | Skala całego interfejsu oraz kompaktowe lub przestronne menu |
| `Przebiegi` | Czyste (kolor klipu) albo kolory widmowe, opcjonalnie z osobnymi kanałami stereo |
| `Nazwy nut`, `Czarne klawisze` | Nazwy angielskie, germańskie lub solfeżowe, z krzyżykami albo bemolami |
| `Styl pluginów` | Wygląd okien wbudowanych pluginów: automatyczny albo jeden styl dla każdego pluginu |
| `Animacje`, `Częstotliwość animacji` | Animacje interfejsu i to, jak często poruszają się kursor odtwarzania i mierniki |
| `Wolniejsza animacja, gdy LYNX SHARE działa w tle` | Windows i macOS: gdy fokus ma inny program, kursor odtwarzania i mierniki poruszają się najwyżej 30 razy na sekundę (domyślnie włączone; oszczędza CPU) |
| `Rysuj z użyciem GPU (Direct2D)` | Wyłącz, jeśli sterownik grafiki się wiesza albo ekran migocze |
| Uruchamianie | Ekran powitalny, dźwięk startowy i szukanie nowych pluginów w tle przy każdym starcie |
| Edycja | Klawiatura jako pianino, zostawianie otwartych edytorów kanałów, zapamiętywanie czasu przeszukiwania, zapętlanie rozciągniętych klipów patternów |
| `Odłączaj wszystkie nowe pluginy` | Włączone: okno dodanego pluginu otwiera się odłączone, nad panelami. Wyłączone (domyślnie): otwiera się zadokowane w głównym oknie |
| `Malowanie monofoniczne w piano rollu` | Włączone: narzędzie Paint zastępuje nuty pod każdą nową nutą, a Shift maluje nad nimi. Wyłączone: odwrotnie |
| `Automatycznie zaznaczaj powiązane moduły` | Fokus na oknie pluginu zaznacza jego ścieżkę Mixera. Domyślnie włączone |
| `Domyślnie wyłącz priorytet klawiatury do grania` | Dla pluginów dodawanych od tej chwili. Domyślnie wyłączone |
| `Maksymalna liczba kroków cofania` | Od 25 do 1000 |
| `Zarządzaj komunikatami` | W sekcji `Wskazówki i ostrzeżenia`. Zaznaczone komunikaty są pokazywane. Odznacz jeden, żeby pominąć jego pytanie |
| Kopia zapasowa | Jak często zapisywana jest kopia, ile ich jest trzymanych na projekt, oraz `Otwórz folder kopii zapasowych`. `Pytaj o nazwę i lokalizację przy zapisie nowego projektu (okno Zapisz jako z FL)` włącza z powrotem okno Save as po `Nie pokazuj tego więcej` |
| `Uruchamiaj pluginy w osobnym procesie` | Plugin, który się wiesza, nie zabiera LYNX SHARE ze sobą. Domyślnie wyłączone |
| `Zastępuj brakujące pluginy odpowiednikami LYNX SHARE` | Domyślnie włączone. Gdy projekt używa pluginu innego producenta, który nie jest zainstalowany, wczytuje się zastępnik LYNX SHARE z pasującymi ustawieniami, jeśli taki ma. Projekt zachowuje oryginalny plugin i używa go ponownie, gdy zostanie zainstalowany |
| `Ogranicz liczbę otwartych edytorów pluginów` | Otwartych zostaje najwyżej 25 okien edytorów pluginów. Domyślnie włączone |
| `Raporty o awariach` | Pytaj po awarii lub zawieszeniu (domyślnie), zawsze wysyłaj albo nigdy nie wysyłaj |
| `Sprawdzaj aktualizacje automatycznie` | Sprawdzanie aktualizacji przy starcie, z `Sprawdź teraz`. Gdy ostatnie automatyczne sprawdzenie się nie powiodło, wiersz pod nim mówi, kiedy i dlaczego |
| `Tryb offline (żadnego połączenia sieciowego)` | Bez sprawdzania aktualizacji, wysyłania raportów o awariach, pobierania modeli i sesji na żywo, od chwili włączenia i przy każdym starcie. Tytuł okna pokazuje `(offline)`, a linki internetowe są kopiowane zamiast otwierać przeglądarkę. `LYNX_OFFLINE=1` lub `--offline` włączają go na jedno uruchomienie |

## Motyw

`Opcje › Motyw (kolory, tło)...`

| Ustawienie | Co robi |
|---|---|
| Pole motywu | Wybiera preset. `Importuj...` i `Eksportuj...` czytają i zapisują pliki `.lynxtheme`, `Zapisz preset...` zachowuje bieżący motyw, `Domyślny motyw` przywraca motyw domyślny |
| `Kolor akcentu`, `Tło`, `Obszar roboczy` | Trzy kolory motywu. Kolor obszaru roboczego może automatycznie podążać za tłem |
| Obraz obszaru roboczego | PNG, JPEG lub GIF za oknami, z `Dopasowanie obrazu`, `Krycie obrazu` i `Przyciemnij obraz` |
| Dźwięk startowy | Twój własny dźwięk do 30 sekund albo własny dźwięk LYNX SHARE (`Domyślny dźwięk`) |

## Pliki

`Opcje › Ustawienia plików (foldery wyszukiwania)...`

| Ustawienie | Co robi |
|---|---|
| Foldery wyszukiwania brakujących sampli | Okno Brakujące pliki samo przeszukuje te foldery i ich podfoldery |
| Foldery Browsera | Pokazywane na liście folderów Browsera i też przeszukiwane pod kątem brakujących sampli |
| Foldery pluginów | Skanowane w poszukiwaniu pluginów przez `Opcje › Skanuj pluginy` |

## Dodatki LYNX

`Opcje › Dodatki LYNX...`. Własne dodatki LYNX SHARE w jednym miejscu. Niektóre, które zmieniają tylko wygląd, są domyślnie włączone, podobnie jak kilka małych dodatków: pliki MIDI upuszczone na Playlistę stają się klipami patternu, uchwyt wzmocnienia klipu zostaje w widoku, nowe projekty w układzie Clip-launch dostają ścieżkę miksera dla każdej ścieżki, lista Ostatnie i jeden wiersz na plugin na listach pluginów oraz podgląd MIDI, uzupełnianie klawiszem Tab i Ostatnio pobrane w Browserze, a w układzie Clip-launch upuszczone audio podąża za tempem. Dwa z włączonych zmieniają brzmienie: rozciągnięte klipy patternu powtarzają swój pattern, a w układzie Simple upuszczona pętla przyjmuje tempo i tonację znalezione w jej audio. Pozostałe są wyłączone. **FL-exact** wyłącza wszystkie dodatki oprócz dwóch, które ma też FL Studio: Esc zamykający okno z fokusem i ekran powitalny. **Recommended** przywraca każdemu wartość domyślną. Każdy przełącznik to to samo ustawienie co w menu lub na stronie, które wymienia jego wiersz, a wiersz każdego domyślnie włączonego to mówi.

| Ustawienie | Co robi |
|---|---|
| `Miernik głośności obok Mastera (LYNX)` | Głośność krótkoterminowa i zintegrowana (LUFS) oraz true peak Mastera, z przyciskiem Reset |
| `Pokaż tylko używane inserty` | Ukrywa inserty Mixera, których nic nie używa |
| `Zachowaj połączenia z usuniętymi insertami, wyszarzone (LYNX)` | Usunięcie inserta zachowuje połączenia, które do niego szły, więc można je połączyć ponownie |
| `Grupy miksera podążają za Playlistą (LYNX)` | Grupy Mixera odzwierciedlają grupy ścieżek Playlisty |
| `Ścieżki automatyzacji` | Automatyka może leżeć na ścieżkach pod ścieżką Playlisty |
| `Linijka: takty utworu (LYNX)` | Linijka Piano Roll pokazuje numery taktów miejsca w utworze, w którym gra pattern |
| `Pokazuj wartość kontrolki obok myszy po najechaniu (LYNX)` | Wartość pokazuje się obok kursora, nie tylko na pasku podpowiedzi |
| `Po nagrywaniu w pętli gra tylko ostatnie przejście` | Wcześniejsze przebiegi zostają pod nim, wyciszone |
| `W pokazuje lub ukrywa okno zaznaczonego urządzenia` | Klawisz dla widoku Device |
| `Zaznaczenie urządzenia zaznacza jego insert w Mikserze` | Mixer podąża za urządzeniem wybranym w widoku Device |
| `Używaj kontrolera do gier` | Ten sam przełącznik, co na stronie MIDI |
| `Przeciąganie nagłówka ścieżki przenosi ścieżkę (LYNX)` | Włączone. Zwykłe przeciągnięcie nagłówka ścieżki Playlisty przesuwa ścieżkę. Wyłączone: robi to tylko `Alt`+przeciąganie, jak w FL Studio |
| `Ctrl+V pastes files copied in the file manager (LYNX)` | Włączone. Pliki audio lub MIDI skopiowane w menedżerze plików są wklejane tak, jak umieściłoby je upuszczenie: w Playliście, Channel Racku lub Browserze |
| `Przeciągnij slot efektu na inny insert, aby go skopiować (LYNX)` | Włączone. Nazwa slotu przeciągnięta z panelu efektów na pasek kopiuje efekt z jego ustawieniami |
| `Zapisz jako i Zapisz w nowym folderze projektu używają okna Zapisz jako (LYNX)` | Wyłączone. Zapisz jako dla już zapisanego projektu używa okna Save as zamiast okna wyboru pliku |
| `Shift+drag a selected channel's volume or pan knob: every selected channel follows (LYNX)` | Włączone. Gdy w Channel Racku zaznaczonych jest kilka kanałów, gałka przesuwa się na każdym z nich |
| `Gałki i przełączniki wyciszenia zaznaczonego kanału zmieniają wszystkie zaznaczone kanały (LYNX)` | Wyłączone. To samo bez `Shift`, także dla resetu i przełącznika wyciszenia, jak w mikserze Ableton Live |
| `Ostatnio pobrane w Browserze (LYNX)` | Włączone. Browser wymienia pliki audio, które trafiają do twojego folderu Pobrane, każdy z przyciskiem `Analizuj`, a komunikat proponuje analizę nowego. Zobacz [Browser](/wiki/browser/#recent-downloads) |
| `Audio upuszczone w układzie Clip-launch podąża za tempem` | Włączone. Audio upuszczone w układzie Clip-launch jest dopasowywane warpem do tempa projektu (Auto-warp), w tym samym kroku cofania co upuszczenie |
| `Audio upuszczone na Playlistę podąża za tempem (układ Pattern, LYNX)` | Wyłączone. To samo w układzie Pattern, gdzie FL Studio zostawia upuszczony klip bez zmian |

## Projekt

![Strona Projekt: ustawienia czasu, groove i strojenie, podstawa czasu i opcje Playlisty](/assets/img/wiki/settings-project.webp)

`Opcje › Ustawienia projektu (tempo, metrum)...`

| Ustawienie | Co robi |
|---|---|
| `Ustawienia czasu` | Podział czasu (miary na takt, kroki na miarę) albo tradycyjne metrum (licznik i mianownik) |
| `Tempo`, `Miary na takt` | Tempo projektu i liczba miar w takcie |
| `Swing`, `Master pitch` | Globalna ilość swingu i master pitch w centach |
| `Automatyczne przenikanie` | Nakładające się klipy audio na ścieżce przenikają się na długości nakładki |
| `Domyślny fade`, `Domyślny crossfade` | W sekcji `Fade'y i crossfade'y klipów`: długość i kształt fade'ów, które dodaje LYNX SHARE (5 ms, krzywa S lub prosta), i jego crossfade'ów (10 ms, krzywa S lub stała moc). To twoje ustawienia, nie projektu |
| `Importowane i upuszczone klipy audio dostają fade in i fade out (LYNX)`, `Nagrane klipy audio dostają fade in i fade out (LYNX)`, `Cięcie daje obu kawałkom fade w miejscu cięcia (LYNX)` | Domyślnie wyłączone, bo FL Studio nie ma żadnego z nich. Są też w Dodatkach LYNX |
| `Crossfade na cięciu` | Bez crossfade'u albo crossfade na lewo od cięcia, na prawo od niego lub wyśrodkowany na nim |
| `Jak w FL (bez fade'ów)` | Wyłącza każdy przełącznik i przywraca długości i kształty |
| `Przejście compu` | Długość przenikania używana przy comp ujęć, w milisekundach |
| `Odtwarzaj ucięte nuty w klipach` | Nuta, która zaczyna się przed klipem patternu, gra od początku klipu |
| `Szybkie usuwanie trzasków dla grup cięcia` | Szybsze wygaszanie, gdy grupy cięcia ucinają nuty |
| `Prawo panoramy` | Kołowe (środek przy 0 dB, +3 dB po stronie, w którą przesunięto panoramę) albo Trójkątne (głośniejsza strona zachowuje poziom). Dla insertów Mixera i kanałów Samplera |

## Customize

Okno `Dostosuj` nie jest stroną Ustawień. Kliknij pasek narzędzi prawym przyciskiem i wybierz `Dostosuj pasek narzędzi...`, albo kliknij prawym przyciskiem nagłówek ścieżki Playlisty i wybierz `Elementy nagłówka ścieżki...`.

| Karta | Co robi |
|---|---|
| `Pasek narzędzi` | Które panele paska narzędzi są widoczne, ich kolejność i szerokości oraz twoje własne presety paska narzędzi |
| `Przypięte akcje` | Polecenia przypięte do paska narzędzi z palety poleceń |
| `Nagłówek ścieżki` | Kontrolki pokazywane przez połączone nagłówki ścieżek Playlisty oraz głośność jako suwak lub gałka |
| `Menu` | Wybierz menu główne lub menu prawego przycisku, a potem ukrywaj, przesuwaj lub koloruj jego pozycje i dodawaj separatory. `Resetuj to menu` i `Resetuj wszystkie menu` przywracają stan wyjściowy. Ukryta pozycja nadal działa z palety poleceń i przez swój skrót |

## Info

`Opcje › Informacje o projekcie...`. Tytuł, autor, gatunek, link i komentarze projektu oraz `Pokazuj tę stronę po otwarciu projektu`. Stopka pokazuje, kiedy projekt powstał, i czas pracy.

## Gdzie LYNX trzyma cache

LYNX SHARE trzyma część pracy na dysku, żeby kolejne odtwarzanie lub otwarcie było szybsze. Te pliki można usunąć w każdej chwili. Powstają ponownie, gdy są potrzebne, i żaden projekt od nich nie zależy, poza jednym przypadkiem opisanym niżej.

| Co | Gdzie | Rozmiar |
|---|---|---|
| Rozciągnięte kopie sampli (powstają, gdy zmieniasz tempo lub wysokość) | Folder `LYNX-cache` w systemowym folderze tymczasowym | Przycinany do 3/4 z 1 GB, gdy przekroczy 1 GB, od najstarszych |
| Zdekodowane kopie sampli innych niż WAV, do szybkiego odtwarzania | Ten sam folder `LYNX-cache` | Przycinany do 3/4 z 2 GB, gdy przekroczy 2 GB, od najstarszych |
| Obrazy przebiegów (`wavecache`) | Folder cache LYNX SHARE (niżej) | Najwyżej 600 plików; najstarsze znikają pierwsze |
| Obrazy pluginów na liście pluginów (`plugin-thumbs`) | Folder cache LYNX SHARE | Małe |
| Dźwięk wyciągnięty z wideo, M4A / AAC zdekodowane do WAV i piknięcia ADR (`video-audio`, `adr`) | Folder cache LYNX SHARE | Bez limitu |

Folderem cache LYNX SHARE jest `~/.cache/LYNX` w Linuksie (lub pod `$XDG_CACHE_HOME`), `~/Library/Caches/LYNX` w macOS i folder ustawień `LYNX` w Windows (`%APPDATA%\LYNX`).

Przycinanie działa raz na sesję, w tle. Pozostałe pliki tymczasowe w cache rozciągania starsze niż godzina są również usuwane.

Uważaj na jeden przypadek: gdy wysyłasz dźwięk z wideo na Playlistę, projekt wskazuje na wyodrębniony plik WAV w `video-audio`. Nie opróżniaj tego folderu, dopóki projekt go używa. `Plik › Zbierz wszystko i zapisz` kopiuje takie pliki do projektu.

## Posprzątaj projekt

Te polecenia usuwają pliki projektu i najpierw pytają:

| Polecenie | Co robi |
|---|---|
| `Plik › Usuń nieużywane nagrania i zapisz...` | Usuwa ujęcia tego projektu w jego folderze `Audio/Recorded`, których nie używa żaden kanał ani klip, a potem zapisuje. Trafiają do kosza, jeśli system go ma. Najpierw zapisz projekt. Gdy zamykasz projekt, który ma ujęcia, których nie użyje, LYNX SHARE pyta o to samo |
| `Narzędzia › Makra › Usuń nieużywane klipy audio` | Usuwa klipy audio, które nie leżą na żadnej ścieżce Playlisty |
| `Plik › Zbierz wszystko i zapisz` | Kopiuje do folderu projektu pliki spoza niego i zapisuje |

Kopie zapasowe i autozapisy są w folderze `autosave` folderu ustawień. LYNX SHARE rotuje je samodzielnie.

Jeśli zapis zostanie przerwany, obok projektu może zostać ukryty plik o nazwie w stylu `.<project>_temp<letters>.lynx`. To częściowa kopia. Jeśli sam projekt otwiera się poprawnie, możesz ją usunąć.

## Warto wiedzieć

- Podstawa czasu jest stała i wynosi 960 ticków na ćwierćnutę. Projekty z FL Studio są do niej przeliczane.
- Zmian metrum w trakcie utworu nie ma na stronie Projekt. Dodaj znacznik metrum na linijce Playlisty.
- `Uruchamiaj pluginy w osobnym procesie` dotyczy pluginów otwieranych od tej chwili. Otwórz projekt ponownie, żeby przenieść pozostałe.
- Ustawień aktualizacji nie ma w wersji ze Sklepu Microsoft, bo aktualizuje ją Sklep.
- Skróty są w `Opcje › Zarządzaj skrótami...`, nie na stronie Ustawień.
- Niektóre przełączniki są w menu, nie w tym oknie. `Niska latencja podczas nagrywania` jest w menu opcji nagrywania obok przycisku nagrywania i w menu `Nagrywanie na dysk` Mixera. `Styl klawiatury` jest w menu View Piano Roll.
- Baza pluginów to folder, `Baza pluginów` w folderze `LYNX` w twoich dokumentach. Możesz go uporządkować w menedżerze plików.

## Powiązane

- [Ustawienia audio](/wiki/audio-setup/)
- [Kontrolery MIDI](/wiki/midi-controllers/)
- [Skróty](/wiki/shortcuts/)
- [Pluginy](/wiki/plugins/)
- [Układy](/wiki/layouts/)
