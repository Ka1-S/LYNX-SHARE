---
source: 47827f9132
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
MPE (MIDI Polyphonic Expression) pozwala, aby każda nuta miała własny bend, slide i nacisk, tak jak grają Seaboard, Linnstrument czy Push 3. To dodatek LYNX SHARE: FL Studio nie ma przełącznika MPE. LYNX SHARE mapuje MPE na właściwości nut, które Piano Roll już ma.

## Czym staje się każdy gest

| Na kontrolerze | Komunikat MIDI | Właściwość nuty | Gdzie to widać |
|---|---|---|---|
| Przesunięcie palca w bok lub wygięcie klawisza | Pitch bend na własnym kanale nuty | `Dostrojenie`, w centach | Pole toru Piano Rolla: `Dostrojenie` |
| Przesunięcie palca w górę i w dół (slide, barwa) | CC 74 | `Mod X` | Pole toru: `Mod X` |
| Mocniejszy nacisk po dotknięciu | Channel pressure | `Mod Y` | Pole toru: `Mod Y` |

Skale:

- Pitch bend: zakres bendu kanału członkowskiego to 48 półtonów, domyślnie według specyfikacji MPE. Fine pitch mieści od -120 do +120 centów, więc szeroki bend jest obcinany na 1,2 półtonu.
- CC 74: środek (64) to `Mod X` 0,5, czyli środek. Niższe wartości schodzą ku 0, wyższe idą ku 1.
- Nacisk: brak nacisku to `Mod Y` 0,5, pełny nacisk to 1. `Mod Y` poniżej 0,5 nie wysyła nacisku.

## Włącz

1. Otwórz `Opcje › Ustawienia MIDI...` (`F10`).
2. Znajdź urządzenie. Na pierwszej liście, na której jest `Dowolny kanał MIDI`, wybierz `Kontroler MPE` (na końcu listy).
3. W polu obok wybierz kanały członkowskie, od `Kanał 2` do `Channels 2-16`. Dolna strefa MPE używa kanału MIDI 1 jako kanału master, a kanałów od 2 w górę po jednym na nutę.
4. Graj. Zaznacz w [Channel Racku](/wiki/channel-rack/) kanał z instrumentem, który podąża za tymi wartościami.

Sampler i wbudowany syntezator LYNX SHARE podążają za fine pitch, `Mod X` i `Mod Y`. Plugin innego producenta dostaje MPE, gdy włączone jest `MPE` w sekcji `MIDI` w `Ustawienia wrappera` okna pluginu. Każda nuta wychodzi wtedy na własnym kanale MIDI, od 2 do 16, z fine pitch jako pitch bendem tego kanału, `Mod X` jako CC 74 i `Mod Y` jako naciskiem. Pluginy, które czytają strojenie na nutę VST3, dostają wysokość tą drogą.

## Nagrywanie i edycja

Nagrane nuty zachowują po jednej wartości z tych trzech na nutę. Pokazują się jako zwykłe nuty w [Piano Rollu](/wiki/piano-roll/), a pole toru je edytuje.

W widoku klipu układu Clip-launch zakładka `MPE` pokazuje krzywe każdej nuty. Sety Live z ekspresją na nutę otwierają się z ich krzywymi. Zakładka ma tory `Slide`, `Nacisk`, `Velocity` i `Velocity puszczenia`, wybierane z menu `Pokaż ścieżkę:`. Na torze kliknij linię, aby dodać punkt, przeciągnij punkt, aby go przesunąć, i kliknij go dwukrotnie, aby usunąć. `B` to Draw Mode: przeciągnij, aby narysować krzywą. Krzywe obejmują pitch bend, slide i nacisk.

## Ograniczenia

- Obsługiwana jest tylko dolna strefa.
- MPE trafia tylko do fine pitch, `Mod X` i `Mod Y`. To nie jest ogólny routing modulacji na głos.
- Nie porównano tego z nagranym wzorcem z innego programu ani nie wypróbowano z prawdziwym kontrolerem MPE we własnych testach LYNX SHARE.

## Powiązane

- [Kontrolery MIDI](/wiki/midi-controllers/)
- [Piano Roll](/wiki/piano-roll/)
- [Układy](/wiki/layouts/)
