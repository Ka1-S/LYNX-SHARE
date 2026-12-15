---
source: 98b33eb98a
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![Mixer](/assets/img/mixer.webp)

Każdy kanał gra przez insert Mixera (ścieżkę Mixera, nazywaną też insertem). Ścieżki Playlisty nie są ścieżkami Mixera: zawierają tylko klipy, a klip gra przez inserty swoich kanałów, gdziekolwiek leży, więc ścieżka Playlisty 1 to nie insert 1. Każdy insert ma suwak, panoramę, wyciszenie i solo, miernik szczytów, do 25 slotów efektów z własną ilością dry/wet oraz wbudowany korektor. Wszystkie inserty kończą w Masterze, chyba że poprowadzisz je gdzie indziej. Naciśnij `F9`, żeby pokazać lub ukryć Mixer.

Projekt może mieć do 500 insertów. Mixer ma pasek dodawania nowego. Pole w pasku tytułu Mixera wybiera jeden z ośmiu układów pasków, od `Kompaktowy` do `Bardzo duży`.

## Dodaj efekt do kanału

1. W [Channel Racku](/wiki/channel-rack/) zaznacz kanał i naciśnij `Ctrl+L`. Kanał trafia do wolnego insertu, który przejmuje jego nazwę i kolor.
2. Naciśnij `F9`, żeby pokazać Mixer, i kliknij pasek tego insertu.
3. W panelu efektów kliknij pusty slot i wybierz efekt.
4. Kliknij nazwę slotu, żeby pokazać lub ukryć okno efektu.
5. Kliknij kontrolkę slotu, żeby ominąć efekt i porównać.

## Wyślij kanał do insertu

W Channel Racku przeciągnij pole trasy kanału (albo użyj na nim kółka), żeby wybrać numer insertu. Dwuklik na polu pokazuje ten insert w Mixerze.

`Ctrl+L` w Channel Racku działa na kilku zaznaczonych kanałach naraz. Każdy trafia do własnego wolnego insertu.

Przy aktywnym Mixerze `Ctrl+L` (`Kieruj zaznaczone kanały do tej ścieżki`) kieruje zaznaczone kanały do zaznaczonego insertu, a `Ctrl+Shift+L` (`Kieruj zaznaczone kanały, zaczynając od tej ścieżki`) kieruje je do kolejnych insertów, zaczynając od niego.

Żeby połączyć ścieżki Playlisty z insertami w pary, `Połącz ścieżki Playlisty ze ścieżkami miksera` w menu Playlisty łączy ścieżkę 1 z insertem 1, ścieżkę 2 z insertem 2 i tak dalej, w bieżącym projekcie. Wskazanie nagłówka ścieżki Playlisty mówi, gdzie słychać jej klipy (`Podpowiedzi routingu (LYNX)` w Settings › LYNX extras).

## Zaznaczaj i przesuwaj inserty

- Kliknij pasek, żeby go zaznaczyć.
- `Ctrl`+klik albo przeciągnięcie przez paski zaznacza zakres. `Ctrl+Shift`+klik dodaje lub usuwa jeden.
- Przeciągnij pasek na bok albo naciśnij `Alt+Left` i `Alt+Right`, żeby przesunąć zaznaczone inserty.
- Kliknij pasek prawym przyciskiem, żeby zobaczyć menu insertu. `F2` zmienia nazwę i kolor zaznaczonego insertu.
- `Del` lub `Delete` w menu insertu usuwa zaznaczone inserty. LYNX SHARE najpierw pyta. Zaznacz `Zapamiętaj wybór`, żeby następnym razem pominąć pytanie.

Przesuwanie, wstawianie i usuwanie insertów zachowuje sendy, sidechainy i automatykę przy ich insertach.

Sekcja `Mikser` w menu insertu i `Opcje › Mikser` mają jeszcze dwa polecenia. `Ułóż inserty jak w Playliście` przenosi inserty powiązane ze ścieżkami Playlisty na początek, w kolejności Playlisty. Gdy włączone jest `Zachowaj połączenia z usuniętymi insertami, wyszarzone (LYNX)`, wysyłki, które szły do usuniętego insertu, zostają wyszarzone, więc możesz je połączyć ponownie.

## Prawo panoramy

Pokrętło panoramy insertu działa według prawa panoramy z FL Studio. Projekt przechowuje wybór w `Opcje › Ustawienia projektu (tempo, metrum)...`, w sekcji `Prawo panoramy`. Nowe projekty zaczynają od `Kołowe`. Projekt zaimportowany z FL Studio zachowuje prawo, z którym został zapisany.

| Prawo | Środek | Panorama na jedną stronę |
|---|---|---|
| `Kołowe` | Obie strony przy 0 dB | Strona, w którą przesuwasz, rośnie do +3 dB na krawędzi. Druga opada i na krawędzi milknie |
| `Trójkątne` | Obie strony przy 0 dB | Głośniejsza strona zostaje przy 0 dB, druga opada po prostej do ciszy |

Kilka wartości dla dźwięku mono przesuniętego w prawo:

| Pokrętło | `Kołowe` lewy / prawy | `Trójkątne` lewy / prawy |
|---|---|---|
| Środek | 0 dB / 0 dB | 0 dB / 0 dB |
| 50 % w prawo | -5,3 dB / +2,3 dB | -6,0 dB / 0 dB |
| 100 % w prawo | cisza / +3,0 dB | cisza / 0 dB |

Prawo stosują inserty Mixera i kanały Samplera. Ustawia też panoramę kanałów hostujących pluginy w projektach z poziomami FL. Tam panorama porusza się krokami co 1/64, jak w FL Studio.

LYNX SHARE ma tylko dwa prawa z FL Studio. Nie ma listy innych praw (-2,5 dB, -4,5 dB, -6 dB) ani trybu panoramy na ścieżkę. Jeśli miks brzmi na bokach głośniej, niż się spodziewasz, spróbuj `Trójkątne`.

Zobacz [Podstawy miksowania](/learn/mixing-basics/), jeśli chcesz zacząć od panoramy.

## Wyciszenie i solo

Kliknij kontrolkę wyciszenia, żeby wyciszyć insert. Kliknij ją prawym przyciskiem albo z `Ctrl`, żeby włączyć solo. `S` włącza solo na zaznaczonych insertach, a `Alt+S` włącza je razem z insertami, które je zasilają.

Wyciszony insert nadal porusza miernikiem. W nowych projektach i w zaimportowanych projektach FL Studio nadal też uruchamia swoje efekty, a odcięte jest tylko jego wyjście do Mastera i jego wysyłki. Aby wyciszony insert przestał przetwarzać dźwięk, włącz `Wyciszone inserty nie przetwarzają (LYNX, oszczędza CPU; ten projekt)` w sekcji `Mikser` menu insertu lub w `Opcje › Mikser`. Jego miernik się wtedy zatrzymuje, a efekty startują od zera po wyłączeniu wyciszenia.

## Efekty

Panel efektów pokazuje sloty zaznaczonego insertu, po dziesięć wierszy naraz; lista się przewija, gdy insert ma ich więcej. Karta `+` pod listą dodaje slot, jeden na kliknięcie, do 25.

- Przeciągnij slot albo użyj kółka nad nim, żeby przesunąć go w górę lub w dół.
- Kliknij slot prawym przyciskiem, żeby zobaczyć jego opcje (zastąp, przesuń, usuń).
- `Usuń...` w menu slotu, albo `Del`, gdy menu jest otwarte, pyta przed usunięciem pluginu, tak jak w FL Studio. Z zaznaczonym `Zapamiętaj wybór` już nie pyta, a `Zarządzaj komunikatami` w ustawieniach ogólnych przywraca pytanie.
- `Grupuj w rack efektów audio` w menu slotu wkłada efekt do nowego racka, a `Grupuj wszystko w rack efektów audio` robi to dla całego łańcucha. `Rozgrupuj` wkłada efekty racka z jednym łańcuchem z powrotem do slotów.
- Przełącznik w nagłówku panelu włącza lub wyłącza wszystkie efekty insertu. To samo robi wtyczka w rzędzie ikon pod każdym paskiem, jak w FL Studio; kliknij ją prawym przyciskiem, żeby otworzyć edytory efektów insertu.
- Efekt z bazy pluginów w [Browserze](/wiki/browser/) możesz przeciągnąć na insert albo slot efektu.
- Aby skopiować efekt na inny insert, przeciągnij `Zapisz preset jako...` z menu slotu na pasek tego insertu (kopia trafia do jego pierwszego wolnego slotu) albo na slot panelu efektów (zastępuje to, co tam jest). Kopia zachowuje bieżące ustawienia pluginu. Gdy `Przeciągnij slot efektu na inny insert, aby go skopiować (LYNX)` jest włączone, jak domyślnie, możesz też przeciągnąć nazwę slotu z panelu na pasek.
- Aby skopiować cały insert, przeciągnij `Zapisz stan ścieżki miksera jako...` z podmenu `Plik` menu insertu na inny pasek. Ten insert dostaje te same efekty, poziom, panoramę, EQ, nazwę i kolor, a zachowuje własny routing.
- `Czysty wokal` w menu insertu umieszcza na insercie gotowy łańcuch oczyszczania wokalu.

## Edison w slocie

Edison, edytor audio i rejestrator, może siedzieć w dowolnym slocie efektu, po kilka na insert. Jego okno to edytor audio z rzędem elementów sterowania nagrywaniem.

- `Otwórz edytor audio` (`Ctrl+E`) w menu insertu wczytuje Edisona do pierwszego wolnego slotu insertu i otwiera go. `Otwórz edytor audio i nagrywaj` (`Shift+E`) wczytuje go gotowego do nagrywania, gdy utwór gra.
- Tryby nagrywania to `Teraz`, `Na wejściu` (domyślny: czeka, aż wejście przekroczy próg), `Wejście` i `Przy odtwarzaniu`. `Dołącz` umieszcza nowe nagranie za audio, które już tam jest. Maksymalny czas nagrywania to `Bez limitu` lub 1, 3, 5, 10, 30 albo 60 minut: nowy slot startuje na 30, `Otwórz edytor audio i nagrywaj` ustawia 5.
- `Sync` odtwarza audio Edisona w czasie utworu, gdy utwór gra.
- Edison nagrywa dalej po zamknięciu jego okna.
- `Narzędzia › Makra › Usuń wszystkie instancje Edison` opróżnia każdy slot Edison w projekcie, po pytaniu.
- Sloty Edison w projektach FL Studio (.flp) otwierają się z ich audio.

## Korektor insertu

Każdy insert ma własny korektor. Przeciągnij pasmo, żeby ustawić jego częstotliwość i poziom, użyj kółka do szerokości, a dwuklik na paśmie przywraca 0 dB. Kliknij tytuł korektora prawym przyciskiem, żeby go ominąć. Jeśli chcesz Mixera bez wbudowanego korektora, nowe projekty można ustawić tak, by zaczynały z czystym mikserem.

## Routing, sendy i sidechain

![Mixer z zaznaczonym insertem Kick, jego sendami narysowanymi jako kable pod paskami i panelem efektów po prawej](/assets/img/wiki/mixer-sends.webp)

Zaznacz insert, który chcesz poprowadzić. Każdy pozostały pasek ma wtedy przełącznik trasy:

- Kliknij przełącznik na innym pasku, żeby wysłać tam zaznaczony insert. Przeciągnięcie po włączeniu ustawia poziom sendu.
- `Ctrl`+klik prowadzi tylko do tego insertu.
- `Shift`+klik robi send sidechain. `Ctrl+Shift`+klik robi go tylko jako sidechain.
- Prawy klik otwiera te same wybory jako menu.
- Dla wysyłki pre-fader kliknij prawym przyciskiem przełącznik trasy lub pokrętło poziomu wysyłki i zaznacz `Send pre-fader (fader tej ścieżki go nie zmienia)`. Wysyłka jest wtedy oznaczona `PRE`.

Efekty z wejściem bocznym, jak kompresor, mają wybór `Sidechain z`, który wylicza inserty do nasłuchu. Wybranie jednego tworzy trasę za ciebie.

## Grupy i suwaki VCA

Grupy Mixera zwija się strzałką (albo `Alt`+klik dla wszystkich grup). Suwak VCA porusza poziomem swoich insertów, które zachowują własne suwaki. Utwórz go z menu insertu: w sekcji Grupa wybierz `VCA › Nowy VCA z zaznaczonych`.

## Zapas głośności i przesterowania

Mikser liczy w 32-bitowej liczbie zmiennoprzecinkowej, więc ścieżka lub Master może przekroczyć 0 dB i później zejść niżej bez szkody. Sufit jest na wyjściu: karta dźwiękowa oraz eksport do 16- lub 24-bitowych WAV, FLAC, AIFF, MP3, OGG i M4A obcinają każdą próbkę powyżej pełnej skali dokładnie do pełnej skali. LYNX SHARE nie ma ukrytego miękkiego clippera na Masterze, więc przesterowania, które dotrą do wyjścia, brzmią ostro, a miernik Mastera wtedy czerwienieje. WAV 32-bit float zachowuje przesterowania. Żeby brzmieć czysto, zostaw kilka dB zapasu na Masterze: ściągnij suwaki ścieżek w dół albo zakończ łańcuch Mastera limiterem.

## Nagrywanie

Każdy insert ma przycisk uzbrojenia nagrywania: kropkę w rzędzie ikon pod jego paskiem oraz przycisk obok pola wejścia w panelu efektów. Gdy insert jest uzbrojony, Nagrywaj i Odtwórz nagrywają jego wejście audio do klipu Playlisty. Uzbrojony insert bez wejścia nagrywa audio kierowane do niego, w punkcie wybranym w menu pola wejścia (domyślnie `Po EQ`), więc możesz zgrać insert, słuchając go. `Shift+R` uzbraja zaznaczony insert i od razu zaczyna nagrywanie. Zobacz [Nagrywanie](/wiki/recording/).

Gdy wybierzesz wejście zewnętrzne dla insertu, który nagrywa też inne audio, LYNX SHARE pyta, czy przełączyć go na `Tylko wejście zewnętrzne`, aby nagranie zawierało samo wejście. `Mikser › Nagrywanie na dysk › Wyrównuj nagrania do opóźnienia audio` w menu insertu jest domyślnie włączone. Po wyłączeniu nagrane ujęcia są umieszczane bez żadnej kompensacji opóźnienia.

## Klawisze

`Ctrl+L` i `Ctrl+Shift+L` mają to znaczenie tylko wtedy, gdy aktywny jest Mixer.

| Polecenie | Klawisz | Co robi |
|---|---|---|
| Połącz kanały | `Ctrl+L` | Łączy zaznaczone kanały z zaznaczonym insertem |
| Połącz z kolejnymi insertami | `Ctrl+Shift+L` | Łączy zaznaczone kanały z insertami, zaczynając od zaznaczonego |
| Przesuń inserty | `Alt+Left` / `Alt+Right` | Przesuwa zaznaczone inserty |
| Zmień nazwę i kolor | `F2` | Zmienia nazwę i kolor zaznaczonego insertu |
| Solo | `S` | Włącza solo na zaznaczonych insertach |
| Solo ze źródłami | `Alt+S` | Włącza solo na zaznaczonych insertach i insertach, które je zasilają |
| Usuń inserty | `Del` | Usuwa zaznaczone inserty, po pytaniu |
| Uzbrój i nagrywaj | `Shift+R` | Uzbraja zaznaczony insert i zaczyna nagrywanie |
| Otwórz edytor audio | `Ctrl+E` | Wczytuje Edisona do pierwszego wolnego slotu insertu i otwiera go |
| Otwórz edytor audio i nagrywaj | `Shift+E` | To samo, gotowy do nagrywania, gdy utwór gra |

## Warto wiedzieć

- `Miernik głośności obok Mastera (LYNX)` w `Opcje › Mikser` pokazuje głośność krótkoterminową i zintegrowaną (LUFS) oraz true peak wyjścia Mastera, z przyciskiem `Resetuj`.
- `Kompensuj też automatykę suwaka i routingu (LYNX)` w sekcji `Kompensacja opóźnień pluginów` w menu insertu jest włączone w nowych projektach. To ustawienie całego projektu. Przy pluginach dodających opóźnienie odtwarza automatykę suwaków, panoramy, wysyłek i suwaków VCA tak późno jak audio, na które działa. FL Studio opóźnia tylko automatykę pokręteł pluginów, więc tam ten sam projekt brzmi trochę inaczej. Projekty z FL Studio i starsze projekty mają je wyłączone, a `Jak w FL` go nie zmienia.
- Plugin instrumentu z kilkoma wyjściami może grać każde wyjście na własnym insercie. Zobacz [Pluginy zewnętrzne](/wiki/plugins/).
- `Ctrl+L` robi co innego w Channel Racku i w Mixerze. W racku wybiera wolne inserty. W Mixerze używa zaznaczonego insertu.
- Przełączniki tras pojawiają się na innych paskach, nie na zaznaczonym.
- Limit to 500 insertów na projekt i do 25 slotów efektów na insert (w FL Studio domyślnie 10). Pliki `.flp` i `.flm` niosą 10 slotów FL, więc eksport `.flp` wymienia efekty za slotem 10 jako pominięte.
- `Liczba slotów efektów w nowych ścieżkach miksera` w `Opcje › Ustawienia ogólne` ustala, od ilu slotów (od 1 do 25, domyślnie 10) zaczynają dodawane przez ciebie inserty.
- Nagranie Edisona jest przechowywane jako plik WAV w folderze projektu, a nie w pliku projektu.
- Mikser sesji pod siatką klipów należy tylko do układu Clip-launch. Pokazuje te same inserty co ten Mixer. Zobacz [Układy](/wiki/layouts/).

## Powiązane

- [Channel Rack](/wiki/channel-rack/)
- [Nagrywanie](/wiki/recording/)
- [Automatyka](/wiki/automation/)
- [Pluginy zewnętrzne](/wiki/plugins/)
- [Instrumenty i efekty](/instruments-and-effects/)
- [Mierniki głośności](/wiki/loudness-meters/)
- [Wysyłanie do sprzętu zewnętrznego](/wiki/hardware-outputs/)
