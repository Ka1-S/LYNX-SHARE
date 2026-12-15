---
source: 70af28b5b5
review: machine-translated, native review due in 0.1.36 (round 190yq)
---
Edytor audio pokazuje jeden fragment audio jako przebieg fali lub spektrogram. Jego funkcje wzorują się na Edisonie z FL Studio. Zaznaczasz fragment, edytujesz go i wysyłasz wynik do [Playlisty](/wiki/playlist/) albo do kanału Samplera. Twoje zmiany zostają w edytorze, dopóki ich nie wyślesz lub nie zapiszesz.

## Otwórz edytor

| Gdzie | Co się otwiera |
|---|---|
| `Widok › Edytor audio` | Sample zaznaczonego kanału Samplera albo pusty edytor, gdy nie zaznaczono kanału z samplem. Nie ma domyślnego skrótu; ustaw go w menedżerze [Skrótów](/wiki/shortcuts/) (`Otwórz edytor audio`) |
| `Edycja › Edytor audio...` | Pusty edytor, do nagrywania lub otwarcia pliku |
| Channel Rack, prawy klik na nazwie kanału Samplera › `Edytuj sample w edytorze audio...` | Sample tego kanału |
| Strona Samplera, prawy klik na przebiegu fali › `Edytuj w edytorze audio` | Sample tego kanału. Zobacz [Ustawienia kanału](/wiki/channel-settings/) |
| Playlist, menu klipu audio › `Edytuj sampel` | Sample klipu |
| Browser, menu sampla › `Edytuj w edytorze audio...` | Ten plik |
| Mixer, menu insertu › `Edytor audio (nagraj ten insert)...` | Edytor ustawiony na nagrywanie tego insertu |
| Menu przycisku nagrywania › `Nagraj do edytora audio...` | Pusty edytor |

W układzie Clip-launch przycisk `Edycja` w widoku klipu audio otwiera sample w oknie edytora.

## Zaznaczanie

1. Przeciągnij po przebiegu fali, żeby zaznaczyć fragment.
2. `Shift`+klik przesuwa bliższą krawędź zaznaczenia do miejsca kliknięcia.
3. `Ctrl`+klik ustawia kursor bez tworzenia zaznaczenia.
4. Dwuklik zaznacza region pod myszą. Gdy tam nie ma regionu, zaznacza odcinek między otaczającymi znacznikami albo całość.
5. `Ctrl+A` zaznacza wszystko. `Esc` usuwa zaznaczenie.

Narzędzia działają na zaznaczeniu albo na całym audio, gdy nic nie jest zaznaczone. `Wytnij`, `Delete`, `Przytnij` i `Cisza` wymagają zaznaczenia.

Kółko powiększa wokół myszy, a `Shift`+kółko przewija. `Widok › Kółko przewija (LYNX)` zamienia to miejscami: kółko przewija, a `Ctrl`+kółko powiększa.

## Menu Edit

Przycisk menu edytora ma `Plik`, `Format`, `Edycja`, `Zaznacz`, `Narzędzia`, `Regiony`, `Widok`, `Przyciąganie` i `Nagrywaj`. Prawy klik na przebiegu fali otwiera większość pozycji Edit.

| Pozycja | Co robi |
|---|---|
| `Wytnij`, `Kopiuj` | Wycina lub kopiuje zaznaczenie |
| `Wklej ze wstawieniem` | Wstawia schowek w miejscu kursora |
| `Wklej z zastąpieniem` | Zastępuje zaznaczenie zawartością schowka |
| `Wklej z miksowaniem` | Miksuje schowek z audio |
| `Wklej z rozciągnięciem` | Dopasowuje schowek do długości zaznaczenia |
| `Delete` | Usuwa zaznaczenie |
| `Wyczyść (cisza)` | Wycisza zaznaczenie |
| `Przytnij (zachowaj zaznaczenie)` | Zostawia tylko zaznaczenie (`Ctrl+Del`, jak w Edisonie) |
| `Wstaw ciszę...` | Dodaje ciszę w miejscu kursora (`Ins`, jak w Edisonie) |
| `Edycja bez trzasków (płynna)` | Wycina, usuwa, przycina, wkleja i wycisza bez trzasków na krawędziach |

Menu ma też `Wklej z miksowaniem (obwiednia)`, `Wklej z miksowaniem (widmowo)...`, `Wklej z zastąpieniem (perkusja)`, `Wyślij zaznaczenie do nowego kanału Samplera` i `Usuń część za pętlą`.

## Narzędzia i pasek narzędzi

Menu `Narzędzia` jest podzielone na `Obwiednia`, `Amp`, `Przebieg`, `Czas`, `Kanały`, `Synteza`, `Skrypty`, `Bramkowanie szumu`, `Widmowe`, `Regiony` i `Analiza`. Zawiera między innymi `Amp...`, `Normalizuj`, `Fade in`, `Fade out`, `Krzywa fade'u`, `Odwróć`, `Rozciąganie czasu / zmiana wysokości...`, `Resampling...`, `Oczyszczanie (odszumianie)...`, `Korektor...`, `Pogłos splotowy...` i `Konwertuj na MIDI`.

Pasek narzędzi ma przyciski popularnych edycji: `Wytnij`, `Kopiuj`, `Wklej`, `Delete`, `Przytnij`, `Cisza`, `Fade in`, `Fade out`, krzywa fade, `Normalizuj`, `Amp...`, `Odwróć`, `Inwersja`, `Środek`, `Stretch...`, `Resampling...`, `Znacznik`, `Region` i `Ustaw pętlę`.

Narzędzie z ustawieniami otwiera własne okno z `Resetuj`, `Podgląd`, `Akceptuj` i `Anuluj`. `Akceptuj` tworzy jeden krok cofania.

## Cofanie

Edytor ma własną listę cofania, osobną od projektu. `Ctrl+Z` cofa, a `Ctrl+Y` ponawia kroki edytora. Przycisk `Historia cofania` je wyświetla.

Gdy zamykasz edytor z niewysłanymi zmianami, najpierw pyta: `Wyślij do kanału` (albo `Zapisz jako...`), `Odrzuć` lub `Anuluj`.

## Wyślij wynik

Przycisk `Wyślij` ma:

| Pozycja | Co robi |
|---|---|
| `Wyślij do Playlisty jako klip audio` | Umieszcza audio na Playliście |
| `Wyślij do zaznaczonego kanału` | Przekazuje audio zaznaczonemu kanałowi Samplera |
| `Wyślij do nowego kanału Samplera` | Tworzy nowy kanał z tym audio |
| `Wyślij zaznaczenie do nowego kanału Samplera` | To samo, ale tylko z zaznaczeniem |
| `Replace the sample of "..."` | Oddaje audio kanałowi, z którego pochodzi |

`Plik › Zapisz jako WAV` zapisuje je jako plik 16-bitowy, 24-bitowy lub 32-bitowy float. Przycisk przeciągania przeciąga zaznaczenie albo całe audio na Playlistę lub do Channel Racka.

## Upuść plik

Upuść plik audio z [Browsera](/wiki/browser/) lub z systemu na edytor. Gdy trzymasz go nad przebiegiem fali, jest on obrysowany i podaje, co zrobi upuszczenie.

- Pusty edytor otwiera plik.
- Nad audio plik je zastępuje. To jeden krok cofania, więc `Ctrl+Z` przywraca stare audio.
- Przytrzymaj `Ctrl` przy upuszczaniu, żeby wstawić plik w miejscu kursora.

## Klawisze

Działają, gdy edytor ma fokus.

| Klawisz | Co robi |
|---|---|
| `Space` | Odtwarza lub zatrzymuje |
| `R` | Nagrywa |
| `Del` | Usuwa zaznaczenie |
| `Ctrl+Del` | Trim: zostawia tylko zaznaczenie |
| `Ins` | Wstawia ciszę w miejscu kursora |
| `Ctrl+X` / `Ctrl+C` / `Ctrl+V` | Wytnij, kopiuj, wklej |
| `Ctrl+Z` / `Ctrl+Y` | Cofnij, ponów |
| `Ctrl+S` | Zapisz jako WAV |
| `Home` / `End` | Kursor na początek lub na koniec |
| `M` | Dodaje znacznik w miejscu kursora |
| `L` | Odtwarza w pętli |
| `S` | Przebieg fali lub spektrogram |
| `E` | Co edytuje mysz: przebieg fali czy obwiednię |
| `C` | Włącza lub wyłącza edycję bez trzasków |
| `F` | Pełne oddalenie |
| `+` / `-` | Przybliża lub oddala |
| `1` do `5` | Tryb przyciągania |
| `F2` | Właściwości sampla |

## Powiązane

- [Nagrywanie](/wiki/recording/)
- [Ustawienia kanału](/wiki/channel-settings/)
- [Playlist](/wiki/playlist/)
- [Historia cofania](/wiki/undo-history/)
