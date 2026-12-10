---
source: 034d49993c
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Wskaźnik `CPU` na pasku narzędzi pokazuje, ile jednego rdzenia procesora zajmuje audio. 100 % oznacza, że jeden rdzeń jest zajęty przez cały czas trwania audio. Gdy zbliża się do góry, dźwięk trzeszczy. Poniższe kroki idą od najszybszych do największych.

## 1. Znajdź, co jest ciężkie

1. Otwórz `Narzędzia › Monitor wydajności pluginów...` (dwukrotne kliknięcie wskaźnika `CPU` też go otwiera).
2. Odtwórz utwór. Każdy plugin lub wbudowany efekt to wiersz, z kolumnami `Teraz`, `Średnio`, `Peak`, `Najdłuższe` i `Skoki`.
3. Kliknij kolumnę, by posortować. `Tylko pluginy` ukrywa własne instrumenty i efekty LYNX SHARE. `Zamroź` zatrzymuje ruch liczb, żebyś mógł je odczytać, a `Reset przy odtwarzaniu` zaczyna średnie od nowa przy każdym naciśnięciu odtwarzania.
4. Spójrz na `Najdłuższe` i `Skoki`. Plugin, którego pojedyncze wywołanie trwa blisko połowę czasu bufora, jest tym, który powoduje przerywanie dźwięku, nawet jeśli jego średnia jest niska.

Gdy dźwięk się urywa, podpowiedź podaje też najwolniejszy kanał lub efekt w tym bloku. Zobacz [Rozwiązywanie problemów](/wiki/troubleshooting/).

## 2. Smart disable

Efekt lub instrument z Smart disable nie jest wywoływany, gdy nie ma nic do zagrania, więc w ciszy kosztuje prawie nic. Jest włączony domyślnie.

- W `Opcje › Ustawienia audio...` sekcja `CPU` ma `Smart disable`. Jeśli go wyłączysz, każdy efekt jest przetwarzany cały czas, niezależnie od jego własnego przełącznika.
- `Smart disable dla nowych pluginów instrumentów` daje każdemu nowemu kanałowi instrumentu ten przełącznik. Plugin nie jest wtedy wywoływany, gdy nie dostaje nut, a jego dźwięk milczy od 4 sekund.
- Menu slotu efektu i menu okna pluginu mają `Smart disable` dla jednego pluginu.
- `Narzędzia › Makra › Przełącz smart disable dla wszystkich pluginów` włącza go dla wszystkich naraz. LYNX SHARE pokazuje wskazówkę z tą pozycją, gdy jest wyłączony na wielu efektach.

Plugin z długim ogonem, taki jak pogłos, gra dalej, dopóki jego ogon nie ucichnie. Plugin, który wydaje dźwięk sam z siebie (instrument bez nut, generator szumu), nie powinien go mieć włączonego.

## 3. Ciężkie efekty

Większość własnych efektów LYNX SHARE kosztuje niewiele. Kilka jest znacznie cięższych od reszty, głównie te, które dużo modelują lub pracują na całym widmie: na przykład `Fruity Convolver`, `Ember Saturator`, `Quell Denoiser`, `Prism Multiband`, `LuxeVerb`, `Timeprism` i długie pogłosy. Kilka instrumentów, takich jak `Kepler`, `Morphine` i `Ogun`, też jest ciężkich.

- Użyj jednego z nich na szynie zamiast na każdym kanale.
- Zmniejsz jakość lub oversampling ciężkiego efektu podczas pisania utworu, a zwiększ na czas eksportu.
- `Jakość resamplingu` w `Opcje › Ustawienia audio...` kosztuje więcej przy 64 punktach i więcej. Eksport zawsze używa sinc 32-punktowego.
- Zamroź ciężki kanał: kliknij go prawym przyciskiem w Channel rack i wybierz `Zamroź`. Zobacz [Channel rack](/wiki/channel-rack/).

## 4. Rozmiar bufora

W `Opcje › Ustawienia audio...` większy `Rozmiar bufora` daje procesorowi więcej luzu i mniej trzasków, a mniejszy reaguje szybciej, gdy grasz na klawiaturze. Zwiększ go podczas miksowania, a zmniejsz podczas nagrywania. Zobacz [Ustawienia audio](/wiki/audio-setup/).

## 5. Render ahead

`Renderuj z wyprzedzeniem (mniej CPU przy małych buforach)` jest w sekcji `CPU` w `Opcje › Ustawienia audio...`. Jest włączone domyślnie. Ścieżki, na których nikt nie gra na żywo, są renderowane trochę do przodu w innym wątku, więc ciężki projekt utrzymuje mały bufor. Wejścia, kanały, na których grasz, i wszystko, co zasilają, pozostają w czasie rzeczywistym. Edycję na jednej z pozostałych ścieżek można usłyszeć z opóźnieniem do około 25 ms. Jeśli ci to przeszkadza, wyłącz to.

`Wielowątkowe przetwarzanie generatorów` i `Wielowątkowe przetwarzanie miksera` są w tej samej sekcji. Mogą zwiększyć wydajność CPU na komputerze z kilkoma rdzeniami.

## Jak duża jest różnica?

Na komputerze autora własne projekty demo FL Studio, Thief i Exoplanet, grają w LYNX SHARE przy około 0,4 razy takim obciążeniu CPU, jakiego używają w FL Studio. Set Live z ciężkimi pogłosami gra przy około 0,6 razy takim obciążeniu CPU, jakie ma w Live. To pomiary z jednego komputera, nie obietnica, a resztę rozstrzygają twoje pluginy.

## Powiązane

- [Skonfiguruj swoje audio](/learn/audio-setup/)
- [Rozwiązywanie problemów](/wiki/troubleshooting/)
- [Channel rack](/wiki/channel-rack/)
