---
source: b00f9c203e
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
## Mixer

![Mixer z jednym kanałem na ścieżkę](/assets/img/learn/mixing-basics-1.webp)

1. Otwórz Mixer klawiszem `F9`. Każda ścieżka ma kanał: nazwę, panoramę, suwak, wyciszenie, solo i wskaźnik.
2. Kanał Master po lewej to to, co słyszysz i co zapisuje eksport.

## Poziom i panorama

![Opuszczony suwak](/assets/img/learn/mixing-basics-2.webp)

1. Przeciągnij suwak, żeby ustawić poziom ścieżki. Najpierw ustaw poziomy, przed jakimikolwiek efektami.
2. Gałka nad suwakiem przesuwa ścieżkę w lewo lub w prawo.

Gdy panoramujesz dźwięk, jego poziom też się trochę zmienia. W LYNX SHARE, tak jak w FL Studio, ścieżka ustawiona na środku gra z normalnym poziomem (0 dB). Im dalej przekręcisz gałkę, tym głośniejsza robi się strona, w którą ją kręcisz, aż do 3 dB głośniej na samej krawędzi, a druga strona cichnie do zera. Dźwięk panoramowany mocno w lewo lub w prawo jest więc odrobinę głośniejszy niż ten sam dźwięk na środku. Pamiętaj o tym przy ustawianiu poziomów i sprawdź balans jeszcze raz, gdy coś mocno wysuniesz na bok.

To prawo panoramy `Kołowe` z FL Studio. Projekty mogą zamiast tego używać prawa `Trójkątne`, w którym głośniejsza strona nigdy nie dostaje podbicia. Wybór jest w `Opcje › Ustawienia projektu (tempo, metrum)...`, w sekcji `Prawo panoramy`. Projekt z FL Studio przynosi ze sobą własne ustawienie.

## Wyciszenie, solo i wskaźnik

![Solo na jednej ścieżce](/assets/img/learn/mixing-basics-3.webp)

1. Zielony przełącznik wycisza ścieżkę; kliknij go jeszcze raz, żeby ją przywrócić.
2. `S` włącza solo ścieżki: słyszysz tylko ją. Kliknij jeszcze raz, żeby słyszeć wszystko.
3. Pilnuj wskaźnika Master: trzymaj najgłośniejsze szczyty poza czerwonym polem.

## Zapas głośności (headroom)

1. Wewnątrz LYNX SHARE ścieżka lub Master może przekroczyć 0 dB bez szkody: miks jest liczony z dużo większym zapasem, niż ma plik.
2. To, co wychodzi z LYNX SHARE, ma sufit. Karta dźwiękowa oraz eksport do 16 lub 24 bitów, MP3, OGG i M4A obcinają każdą próbkę powyżej pełnej skali do pełnej skali. Na Masterze nie ma miękkiego clippera, więc głośne przesterowania brzmią ostro. WAV 32-bit float je zachowuje.
3. Zostaw kilka dB zapasu: ściągaj suwaki w dół zamiast podbijać Master albo wstaw limiter na koniec Mastera.

Zobacz też [Mixer](/wiki/mixer/).
