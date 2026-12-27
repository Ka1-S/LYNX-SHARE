---
source: 34e958171d
review: machine-translated, native review due in 0.1.36 (round 190zc-D); export with video, sections, converter: machine-translated in round 193c, native review due in 0.1.36
---
LYNX SHARE przechowuje z utworem tekst i obraz: twoje notatki, słowa piosenki i wideo, do którego pracujesz. Wszystko zapisuje się w projekcie.

## Notatki

Otwórz okno notatek z menu `Widok`. Pole na górze wybiera, do czego należą notatki: `Ten projekt`, zaznaczona ścieżka Playlisty, zaznaczony insert Miksera, ostatni znacznik na głowicy lub przed nią, albo zaznaczony klip Playlisty. Tekst podąża za zaznaczeniem, więc każda ścieżka, insert, znacznik i klip ma własne notatki.

- `Zadokuj` stawia okno obok Playlisty, a `Odepnij` otwiera je znowu w osobnym oknie.
- Notatki projektu to ten sam tekst co panel tekstu piosenki i komentarze projektu. W pliku `.flp` są to komentarze FL Studio.

## Tekst piosenki

`Widok › Tekst piosenki` otwiera panel na słowa piosenki, z sekcjami i licznikiem słów. W układzie Simple otwiera go przycisk `Tekst piosenki` na pasku tytułu osi czasu. Zostaw go otwartego podczas nagrywania, by mieć słowa przed oczami.

## Wideo

1. Wybierz `Plik › Importuj › Plik wideo...`. Wideo trafia na ścieżkę wideo w Playliście.
2. Kliknij prawym przyciskiem nagłówek ścieżki wideo i wybierz `Otwórz okno wideo` albo wybierz `Okno wideo` w menu `Widok`. Obraz gra w czasie z utworem i podąża za pozycją odtwarzania, gdy ją przeciągasz.
3. Kliknij prawym przyciskiem klip wideo, aby wybrać `Wyodrębnij dźwięk do klipu audio`, albo przeciągnij jego krawędzie, aby go przyciąć. `Alt` podczas przeciągania wyłącza siatkę klatek.

Pod obrazem są: klatka wstecz, odtwarzanie / stop i klatka naprzód, timecode oraz numer klatki. Strzałki w lewo i w prawo przechodzą o klatkę, gdy okno wideo jest aktywne, a spacja odtwarza tak jak w oknie głównym. Numer liczy klatki od początku utworu w liczbie klatek na sekundę projektu, także tam, gdzie timecode drop-frame pomija numery.

Prawy przycisk w oknie wideo daje `Zachowaj proporcje`, `Zawsze na wierzchu`, `Pełny ekran` i `Wypalony timecode`. Okno wraca w tym samym rozmiarze i miejscu, gdy ponownie otworzysz projekt.

Import używa dekoderów systemu w Windows i macOS, a w Linuksie potrzebuje FFmpeg. Aby zapisać wideo z powrotem z twoim miksem, zaznacz `Wideo (MP4)` pod `Też zapisz` w oknie eksportu. To wymaga FFmpeg w każdym systemie. Zobacz [Eksport](/wiki/exporting/) i [Rozwiązywanie problemów](/wiki/troubleshooting/).

## Powiązane

- [Układy](/wiki/layouts/)
- [Formaty plików](/wiki/file-formats/)
- [Przechodzisz z BandLab, FL Studio Mobile lub GarageBand](/wiki/coming-from-bandlab/)
