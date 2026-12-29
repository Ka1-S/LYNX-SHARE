---
source: 3ad8dcecb3
---
![Okno Zarządzaj skrótami: przeszukiwalna lista akcji z klawiszami każdej z nich](/assets/img/wiki/shortcuts.webp)

To domyślne klawisze w wersji 0.1.33 alfa. `Pomoc › Skróty` (`F1`) pokazuje ściągawkę skrótów w programie. `Opcje › Zarządzaj skrótami...` otwiera edytor widoczny na obrazku, w którym je zmieniasz.

> W macOS program pokazuje klawisze pod nazwami z Maca: Ctrl jest pokazywany jako ⌘, a Alt jako ⌥, tak samo w menu, podpowiedziach, dymkach i polach wyszukiwania. Tekst, który podaje skrót, pokazuje klawisze ustawione przez ciebie.

## Zmiana skrótu

1. Wybierz `Opcje › Zarządzaj skrótami...`.
2. Wpisz w polu wyszukiwania akcję albo klawisz, na przykład `Ctrl+L`. Lista obok ogranicza wyszukiwanie do jednego miejsca, a `Tylko zmienione` pokazuje te, które zmieniłeś.
3. Kliknij akcję.
4. Kliknij `Zmień`, aby zastąpić jej klawisze, albo `Dodaj skrót`, aby dać jej drugi skrót, a potem naciśnij nowe klawisze. `Esc` anuluje.
5. Jeśli klawisze są już użyte w tym samym miejscu, komunikat wskazuje drugą akcję i pozwala przenieść skrót.

`Usuń` czyści klawisze akcji. `Przywróć domyślne` przywraca jedną akcję, a `Resetuj wszystko...` wszystkie. Twoje zmiany są zapisywane w `keys.json` w folderze ustawień (`%APPDATA%\LYNX` w Windows, `~/Library/Application Support/LYNX` w macOS, `~/.config/LYNX` w Linuksie). `Otwórz keys.json` otwiera ten plik.

## Klawisze, które zachowuje system

LYNX SHARE zostawia klawisze macOS, GNOME i KDE Plasma systemowi. Gdy system zajmuje któryś z klawiszy FL Studio, akcja dostaje inny, klawisz FL Studio for Mac tam, gdzie ma on własny. Windows zachowuje każdy klawisz FL Studio. Klawisze ustawione przez ciebie pozostają twoje, a `Zarządzaj skrótami` ostrzega, zanim przypiszesz akcji klawisz zachowywany przez system.

| System | Co się zmienia |
|---|---|
| macOS | Szybka kwantyzacja `⌥⌘Q` (Piano Roll i Playlist), Zatrzymaj dźwięk `⇧⌘H`, Odtwórz lub pauza `⇧⌘Space`, Historia cofania `⌥⇧⌘H`, Eksport › Master `⌥⇧⌘M`. Metronom i Import MIDI w Piano Roll nie mają klawisza. `⌘Q`, `⌘H`, `⌘M`, `⌘W`, `⌘Space` i `⌃⌘F` robią to, co w macOS |
| GNOME | Browser `Shift+Alt+F8`, Klawiatura dotykowa `Shift+Alt+F7`. Przechwytywanie MIDI nie ma klawisza |
| KDE Plasma | `Ctrl+Shift+F4` (następny pusty pattern, bez nadawania nazwy), `Ctrl+Shift+F12` (zamknij wszystkie okna oprócz aktywnego) i `Ctrl+Shift+Alt+L` (widok szczegółów) zastępują `Ctrl+F4`, `Ctrl+F12` i `Ctrl+Alt+L` |

## Transport i nagrywanie

| Klawisz | Co robi |
|---|---|
| `Space` | Odtwarza albo zatrzymuje i wraca tam, gdzie odtwarzanie się zaczęło |
| `Ctrl+Space` | Odtwarza lub pauzuje |
| `Shift+Space` | Odtwarza albo zatrzymuje na początku utworu lub patternu |
| `L`, `Ctrl+L` | Przełącza między trybem Pattern a trybem Song (Ctrl+L jak w FL Studio; Channel Rack, Piano Roll i Mixer używają Ctrl+L do własnego polecenia) |
| `R` | Włącza lub wyłącza nagrywanie |
| `Shift+R` | Nagrywa audio od razu: uzbraja zaznaczony insert i nagrywa |
| `Ctrl+M` | Włącza lub wyłącza metronom |
| `Ctrl+P` | Włącza lub wyłącza odliczanie przed nagrywaniem |
| `Ctrl+I` | Włącza lub wyłącza czekanie nagrywania na pierwszą nutę |
| `Ctrl+B` | Włącza lub wyłącza łączenie nagranych nut |
| `Ctrl+E` | Włącza lub wyłącza wprowadzanie krokowe |
| `Numpad *` / `Numpad /` | Wprowadzanie krokowe: pomiń krok (pauza albo dłużej trzymana nuta) / cofnij o krok |
| `Ctrl+H` | Zatrzymuje dźwięk (all notes off) |
| `Ctrl+T` | Włącza lub wyłącza klawiaturę jako pianino |
| `Alt+Numpad *` / `Alt+Numpad /` | Skok do następnego lub poprzedniego znacznika utworu |

Niektóre z tych klawiszy robią coś innego w edytorze, który ma fokus. W Piano Roll `Ctrl+M` importuje plik MIDI, a `Ctrl+B` duplikuje. W Playliście `Ctrl+P` to tryb Performance.

## Pliki i edycja

| Klawisz | Co robi |
|---|---|
| `Ctrl+N` | Zapisz nową wersję w układzie Pattern (tak jak w FL Studio); Nowy projekt w układach Clip-launch i Prostym |
| `Ctrl+O` | Otwórz projekt |
| `Ctrl+S` | Zapisz |
| `Ctrl+Shift+S` | Zapisz jako |
| `Ctrl+Alt+S` | Zapisz nową wersję (każdy układ) |
| `Ctrl+R` | Eksport audio |
| `Ctrl+Shift+R` | Eksportuj plik MP3 |
| `Ctrl+Shift+M` | Eksportuj plik MIDI |
| `Ctrl+Z` | Cofnij. Naciśnięte ponownie, ponawia ten krok |
| `Ctrl+Alt+Z` | Cofnij wstecz, krok po kroku |
| `Ctrl+Y` lub `Ctrl+Shift+Z` | Ponów |
| `Ctrl+Alt+H` | Historia cofania |
| `Ctrl+F` | Szukaj w Browserze |
| `Alt+F4` | Wyjście z pytaniem o zapisanie zmian (Close FL Studio z FL Studio). W oknie pluginu lub narzędzia zamyka to okno |

## Okna

| Klawisz | Co robi |
|---|---|
| `F5` | Playlist |
| `F6` | Channel Rack |
| `F7` | Piano Roll |
| `F9` | Mixer |
| `Alt+F8` | Browser |
| `F8` | Wybór pluginu |
| `Shift+F8` | Baza pluginów (w Browserze) |
| `Enter` | Maksymalizuje Playlist lub go przywraca |
| `F10` | Ustawienia MIDI |
| `F11` | Info o projekcie |
| `F12` | Zamyka wszystkie okna (pluginy, ustawienia kanałów, narzędzia) |
| `Alt+F12` | Zamyka wszystkie okna pluginów |
| `Ctrl+F12` | Zamyka wszystkie okna oprócz tego, które ma fokus |
| `Alt+F7` | Klawiatura dotykowa |
| `Ctrl+F5` | Tap tempo |
| `F1` | Ściągawka skrótów |
| `Shift+F1` | Przytrzymaj, aby przeczytać pełną podpowiedź kontrolki pod myszą. Puszczenie niczego nie zmienia |

## Clip View i Device View

Te klawisze działają tylko w układu z uruchamianiem klipów.

| Klawisz | Co robi |
|---|---|
| `Ctrl+Alt+L` | Pokaż lub ukryj widok szczegółów |
| `Ctrl+Alt+3` | Clip View |
| `Ctrl+Alt+4` | Device View |
| `Shift+Tab` | Przełącz między Clip View a Device View |
| `Left` / `Right` | Device View: zaznacz poprzednie, następne urządzenie |
| `Del` lub `Backspace` | Device View: usuń zaznaczony efekt |

## Patterny

| Klawisz | Co robi |
|---|---|
| `Numpad +` / `Numpad -` | Następny, poprzedni pattern |
| `Numpad 1` do `Numpad 9` | Wybiera pattern od 1 do 9 |
| `F4` | Następny pusty pattern i nadanie mu nazwy |
| `Ctrl+F4` | Następny pusty pattern, bez nadawania nazwy |
| `Shift+F4` | Pierwszy pusty pattern i nadanie mu nazwy |
| `F2` | Zmienia nazwę i kolor patternu |
| `Ctrl+Shift+C` | Klonuje pattern |
| `Ctrl+Shift+Ins` | Wstawia pusty pattern przed bieżącym |
| `Ctrl+Shift+Del` | Usuwa pattern |
| `Ctrl+Shift+Up` / `Ctrl+Shift+Down` | Przesuwa pattern w górę, w dół |

## Channel Rack

| Klawisz | Co robi |
|---|---|
| `Up` / `Down` | Zaznacza kanał powyżej, poniżej |
| `Shift+Up` / `Shift+Down` | Rozszerza zaznaczenie |
| `Alt+Up` / `Alt+Down` | Przesuwa zaznaczone kanały |
| `Ctrl+A` | Zaznacz wszystkie kanały |
| `Ctrl+X` / `Ctrl+C` / `Ctrl+V` | Wycina, kopiuje, wkleja kroki zaznaczonych kanałów |
| `Ctrl+Shift+Left` / `Ctrl+Shift+Right` | Obraca kroki w lewo, w prawo |
| `Alt+C` | Klonuje zaznaczone kanały |
| `Alt+Del` | Usuwa zaznaczone kanały |
| `Alt+G` | Grupuje zaznaczone kanały |
| `Ctrl+L` | Kieruj do wolnej ścieżki miksera (zaznaczone kanały dostają wolne inserty Mixera) |
| `Ctrl+K` | Włącza lub wyłącza pasy wykresu kroków |
| `1` do `0` | Wycisza lub przywraca kanały od 1 do 10 |
| `Ctrl+1` do `Ctrl+0` | Włącza solo dla kanałów od 1 do 10 |

## Piano Roll

| Klawisz | Co robi |
|---|---|
| `P` `B` `N` `D` `T` `C` `E` `Z` `Y` | Ołówek, Pędzel, Pędzel perkusyjny, Gumka, Wycisz, Nóż, Lasso, Zoom, Odsłuch |
| `S` | Włącza lub wyłącza nuty slide (nowe nuty) |
| `G` / `K` | Poprzedni, następny kanał |
| `H` / `J` | Poprzedni, następny kanał z nutami |
| `Ctrl+A` | Zaznacz wszystko |
| `Ctrl+D` lub `Esc` | Odznacz |
| `Ctrl+C` / `Ctrl+X` / `Ctrl+V` | Kopiuj, wytnij, wklej |
| `Ctrl+B` | Duplikuj |
| `Del` | Usuwa zaznaczenie |
| `Shift+Up` / `Shift+Down` | Przesuwa zaznaczenie o półton |
| `Ctrl+Up` / `Ctrl+Down` | Przesuwa zaznaczenie o oktawę |
| `Shift+Left` / `Shift+Right` | Przesuwa zaznaczenie o jeden krok siatki |
| `Up` / `Down` / `Left` / `Right` | Przewija widok. Z dodatkiem LYNX `Strzałki przesuwają zaznaczenie bez Shift (LYNX)` oraz w układach Clip-launch i Prostym przesuwają zaznaczenie |
| `Ctrl+Shift+Left` / `Ctrl+Shift+Right` | Obraca nuty w obrębie taktu |
| `Backspace` | Wyłącza lub włącza przyciąganie |
| `Ctrl+Q` | Szybka kwantyzacja (początki i długości). `⌥⌘Q` w macOS |
| `Shift+Q` | Kwantyzuje początki |
| `Ctrl+U` | Tnie według siatki |
| `Ctrl+G` | Łączy stykające się nuty |
| `Ctrl+L` | Legato |
| `Shift+D` | Odrzuć długości: nuty tracą długość (nuty-kroki FL, rysowane jako pigułki) |
| `Ctrl+P` | Włącza lub wyłącza porta dla zaznaczenia |
| `Alt+M` / `Shift+Alt+M` | Wycisza, przywraca zaznaczenie |
| `Alt+V` | Włącza lub wyłącza nuty-duchy |
| `Shift+I` | Odwraca zaznaczenie |
| `Shift+G` / `Alt+G` | Grupuje, rozgrupowuje zaznaczone nuty |
| `Alt+C` | Koloruje zaznaczone nuty kolorem nuty |
| `Shift+C` | Zaznacza nuty o tym samym kolorze |
| `Shift+N` | Stempel akordu: brak (pojedyncze nuty) |
| `Ctrl+Ins` / `Ctrl+Del` | Wstawia, usuwa przestrzeń (zaznaczenie czasu) |
| `Ctrl+M` | Importuje plik MIDI |
| `Ctrl+Shift+M` | Eksportuje jako plik MIDI |
| `PageUp` / `PageDown` | Przybliża, oddala |
| `Shift+1` / `Shift+2` / `Shift+3` | Zoom do 1, 4, 16 taktów |
| `Shift+4` | Zoom, aby pokazać wszystko |
| `Shift+5` | Zoom do zaznaczenia |
| `Shift+0` | Centruje widok na kursorze odtwarzania |

### Narzędzia nut

Każdy klawisz otwiera okno jednego narzędzia nut w Piano Roll.

| Klawisz | Co robi |
|---|---|
| `Alt+A` | Arpeggiuj |
| `Alt+S` | Strum |
| `Alt+Y` | Odwróć |
| `Alt+R` | Losuj |
| `Alt+X` | Skaluj poziomy |
| `Alt+K` | Ogranicz do zakresu |
| `Alt+Q` | Kwantyzuj |
| `Alt+U` | Potnij |
| `Alt+F` | Flam |
| `Alt+W` | Claw machine |
| `Alt+O` | LFO |
| `Alt+L` | Articulate |
| `Alt+E` | Riff machine |
| `Alt+P` | Generuj progresję akordów |
| `Ctrl+Alt+Y` | Uruchom ostatni skrypt jeszcze raz |

## Playlist

| Klawisz | Co robi |
|---|---|
| `P` `B` `D` `T` `C` `E` `Z` `Y` `S` | Ołówek, Pędzel, Gumka, Wycisz, Nóż, Lasso, Zoom, Odsłuch, Slip |
| `Ctrl+A` | Zaznacz wszystko |
| `Ctrl+C` / `Ctrl+X` / `Ctrl+V` | Kopiuj, wytnij, wklej |
| `Ctrl+B` | Duplikuj |
| `Del` | Usuwa zaznaczone klipy |
| `Shift+Del` | Usuwa zaznaczone klipy i zamyka luki |
| `Shift+Left` / `Shift+Right` | Przesuń zaznaczone klipy o jeden krok przyciągania w lewo, w prawo |
| `Shift+Up` / `Shift+Down` | Przesuń zaznaczone klipy o jedną ścieżkę w górę, w dół |
| `Up` / `Down` | Przewiń widok o jedną ścieżkę w górę, w dół |
| `Alt+Up` / `Alt+Down` | Przesuń zaznaczone ścieżki w górę, w dół (przewija widok, gdy żadna ścieżka nie jest zaznaczona) |
| `Alt+Left` / `Alt+Right` | Przesuń zaznaczone klipy w lewo, w prawo o drobny krok, bez przyciągania. `Shift+Alt` robi to samo |
| `Ctrl+D` | Odznacz klipy i czas |
| `Shift+I` | Odwróć zaznaczenie |
| `Shift+C` | Zaznacz klipy zaznaczonego źródła |
| `Shift+S` | Włącza lub wyłącza edycję ripple |
| `Backspace` | Wyłącza lub włącza przyciąganie |
| `Alt+M` / `Shift+Alt+M` | Wycisza, przywraca zaznaczone klipy |
| `Shift+M` | Włącza lub wyłącza rozciąganie audio przy zmianie rozmiaru klipów audio |
| `Ctrl+Shift+V` | Czyni zaznaczone klipy unikalnymi |
| `Ctrl+G` | Scala klipy patternów |
| `Ctrl+Shift+G` | Scala podobne klipy patternów |
| `Ctrl+Alt+G` | Scala klipy automatyki |
| `Ctrl+Shift+B` | Klonuje zaznaczone ścieżki Playlisty |
| `Ctrl+Q` | Kwantyzuje początki klipów. `⌥⌘Q` w macOS |
| `7` / `8` | Obniża, podwyższa zaznaczone klipy audio o półton |
| `9` | Odwraca zaznaczone klipy audio |
| `Ctrl+Ins` / `Ctrl+Del` | Wstawia, usuwa długość zaznaczenia czasu na wszystkich ścieżkach |
| `Ctrl+Alt+Ins` | Potnij klipy i wstaw przestrzeń |
| `Ins` | Potnij klip pod kursorem myszy na najbliższej linii siatki |
| `Ctrl+Alt+Home` | Zmiana rozmiaru klipów od lewej, włącz lub wyłącz |
| `Ctrl+Left` / `Ctrl+Right` | Zaznacza poprzedni, następny czas |
| `Ctrl+Enter` | Zaznacza czas wokół zaznaczenia |
| `Alt+T` | Dodaje znacznik czasu |
| `Ctrl+T` | Dodaje znacznik automatycznie |
| `Shift+Alt+T` | Dodaje zmianę metrum |
| `Shift+T` | Umieszcza znacznik pętli |
| `Ctrl+Alt+C` | Konsoliduje zaznaczenie w Playliście |
| `Ctrl+P` | Włącza lub wyłącza tryb Performance |
| `PageUp` / `PageDown` | Przybliża, oddala |
| `Shift+1` / `Shift+2` / `Shift+3` | Zoom do 1, 4, 16 taktów |
| `Shift+4` | Zoom, aby pokazać wszystko |
| `Shift+5` | Zoom do zaznaczenia |
| `Shift+0` | Centruje widok na kursorze odtwarzania |

## Mixer

| Klawisz | Co robi |
|---|---|
| `Alt+Left` / `Alt+Right` | Przesuwa zaznaczone inserty w lewo, w prawo |
| `F2` | Zmienia nazwę i kolor zaznaczonego inserta |
| `S` | Solo dla zaznaczonych insertów |
| `Alt+S` | Solo dla zaznaczonych insertów razem z insertami, które je zasilają |
| `Ctrl+L` | Kieruj zaznaczone kanały do tej ścieżki (zaznaczony insert) |
| `Ctrl+Shift+L` | Kieruj zaznaczone kanały, zaczynając od tej ścieżki (zaznaczony insert) |
| `Alt+L` | Zaznacza kanały połączone z zaznaczonym insertem |
| `Del` | Usuń zaznaczone inserty. LYNX SHARE najpierw pyta |
| `Ctrl+E` | Otwiera edytor audio |
| `Shift+E` | Otwiera edytor audio i nagrywa |
| `Ctrl+Shift+S` | Zapisuje stan zaznaczonego insertu jako... (stan ścieżki Mixera; poza Mixerem to Zapisz jako) |
| `Alt+R` | Renderuje uzbrojone inserty do plików WAV |
| `Shift+Alt+R` | Renderuje zaznaczone inserty do plików WAV |

## Browser

| Klawisz | Co robi |
|---|---|
| `Up` / `Down` | Poprzedni, następny plik (z odsłuchem) |
| `Shift+Up` / `Shift+Down` | Poprzedni, następny plik do zaznaczonego kanału |
| `Enter` | Wczytuje plik do zaznaczonego kanału |
| `Left` | Zamyka folder albo przechodzi do folderu nadrzędnego |
| `Right` | Otwiera folder |
| `F2` / `Shift+F3` | Poprzedni wynik wyszukiwania |
| `F3` | Następny wynik wyszukiwania |
| `Ctrl+Up` | Zamyka wszystkie foldery |

## Warto wiedzieć

- Gdy pianino z klawiatury komputera jest włączone, jego klawisze grają nuty, a większość jednoliterowych skrótów jest wstrzymana (`L` nadal działa). Wyłączasz je przez `Ctrl+T`.
- Skrót działa albo wszędzie, albo w jednym oknie. Skrót przypisany do okna wygrywa z tymi samymi klawiszami działającymi wszędzie, dopóki to okno ma fokus.
- Niektóre akcje nie mają domyślnego klawisza, na przykład Paleta szybkiego dodawania. Nadaj im go w edytorze.
- W Playliście klawisze przesuwające klipy przesuwają wszystkie klipy, gdy żaden nie jest zaznaczony. Drobny krok `Alt+Left` i `Alt+Right` to jeden piksel przy bieżącym zoomie.
- Skróty LYNX SHARE działają też, gdy okno pluginu ma fokus, na przykład `Space`. Zwykłe litery i cyfry trafiają najpierw do pluginu, a `Esc` zamyka jego okno.

## Powiązane

- [Przegląd okna](/wiki/tour/)
- [Ustawienia](/wiki/settings/)
- [Kontrolery MIDI](/wiki/midi-controllers/)
- [Przejście z FL Studio](/wiki/coming-from-fl-studio/)
