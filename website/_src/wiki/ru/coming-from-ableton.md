---
source: 619d0ae31a
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![Раскладка Clip-launch: сетка клипов со сценами рядом с Playlist](/assets/img/cliplaunch.webp)

LYNX SHARE стартует в раскладке Pattern: Channel rack, паттерны и Playlist. Раскладка Clip-launch необязательна и добавляет сетку клипов со сценами рядом с Playlist. LYNX SHARE читает и записывает сеты `.als`. Программа не связана с Ableton.

Эта страница подойдёт и пользователям Bitwig Studio: сетка клипов работает так же, а файлы DAWproject из Bitwig (`.dawproject`) открываются через `Файл › Открыть...` и записываются через `Файл › Экспорт › DAWproject (.dawproject)...`.

## Ваши первые шаги

1. **Выберите раскладку.** При первом запуске LYNX SHARE карточка приветствия спрашивает, откуда вы пришли. Нажмите `Ableton Live или Bitwig`: откроется раскладка Clip-launch. Позже `Вид › Раскладка › Clip-launch (Ableton Live)` в любой момент переключает на неё.
2. **Заполните слот.** Перетащите сэмпл или паттерн из Browser в слот или щёлкните правой кнопкой по пустому слоту и выберите `Поместить сюда паттерн`.
3. **Запустите.** Нажмите на треугольник слева от клипа или на треугольник сцены в столбце `Сцены`, чтобы запустить всю строку. Или откройте один из своих сетов `.als` (ниже).

Что отличается от Live:

- Playlist — это аранжировка, а её дорожки — столбцы сетки. Дорожка, запустившая клип, остаётся в сетке, пока вы не нажмёте `Вернуться к Playlist`.
- Вне сетки клавиши как в FL Studio. `Ctrl+Z` отменяет один шаг, а повторное нажатие возвращает его.
- Преобразуются только некоторые собственные устройства Live (см. «Что стоит знать»). Сторонние плагины приходят с их состоянием.
- В том же проекте работает раскладка Pattern, подход FL Studio с Channel rack и паттернами.

## Открытие сета Live

1. Выберите `Файл › Открыть...` (`Ctrl+O`) и укажите файл `.als`. Читаются сеты, сохранённые в Live 11 и Live 12.
2. Выберите `Вид › Раскладка › Clip-launch (Ableton Live)`, чтобы работать с сеткой клипов: в неё попадают клипы Session и сцены сета.
3. Переключателем `Grid / Both / Song` в заголовке Playlist выберите, что показывать: сетку, Playlist или то и другое.
4. Выберите `Файл › Сохранить`. Программа спросит, куда записать файл `.lynx`. Файл `.als` не меняется.

`Вид › Раскладка › Паттерн (FL Studio)` возвращает прежний режим. Тот же выбор есть в `Опции › Общие настройки...`. Паттерны и Channel rack остаются доступными в обеих раскладках.

## Что чему соответствует

| В Live | В LYNX SHARE |
|---|---|
| Session view | Сетка клипов раскладки Clip-launch |
| Arrangement view | Playlist |
| Дорожки | Дорожки Playlist, они же столбцы сетки клипов |
| Сцены | Сцены, строки сетки клипов. Сцена при запуске может задавать темп |
| Квантование запуска | `Глобально`, `Нет`, от 8 тактов до 1 такта или длительность ноты от 1/2 до 1/32, при желании для каждого клипа отдельно |
| Режимы запуска | `Триггер`, `Гейт`, `Переключение` и `Повтор` |
| Follow actions | Действие A и действие B с вероятностью для каждого |
| Кнопки остановки клипов | В пустом слоте может быть кнопка остановки |
| Back to Arrangement | `Вернуться к Playlist` |
| Режимы варпа | `Доли`, `Тона`, `Текстура`, `Re-Pitch`, `Комплексный` и `Complex Pro` в окне клипа раскладки Clip-launch; см. [Режимы растяжения и варпа](/wiki/stretch-and-warp-modes/) |
| Simpler, Sampler и Drum Rack | Сэмплеры LYNX SHARE |
| Сет `.als` | Файл проекта `.lynx` |

## Сетка клипов

В слоте лежит клип паттерна или аудиоклип.

- Дорожка играет один клип за раз. Запущенный клип заменяет тот, что играет.
- Запуск ждёт следующего шага квантования запуска.
- `Легато` начинает новый клип с позиции, до которой дошёл заменяемый клип. `Цикл` задаётся для каждого клипа отдельно.
- Сцены можно вставлять, удалять и переименовывать.
- Дорожка, запустившая клип, остаётся беззвучной в Playlist, пока вы не нажмёте `Вернуться к Playlist`. Есть опция, возвращающая дорожки, когда транспорт останавливается.

Follow actions выполняются после заданного числа тактов или проходов клипа. Доступны действия `Нет действия`, `Стоп`, `Сыграть снова`, `Предыдущий`, `Далее`, `Первый`, `Последний`, `Любой` и `Другое`. Один переключатель включает или выключает follow actions для всей сетки.

Выберите несколько клипов и выберите `Создать цепочку следующих действий` в их меню (`Ctrl+Shift+Enter`), как в Live: каждый клип играет один раз и переходит к следующему, а последний возвращается к первому. Аудио, брошенное в сетку или Playlist раскладки Clip-launch, подгоняется под темп проекта (`Аудио, брошенное в раскладке Clip-launch, следует темпу` в LYNX extras).

## Что импортируется из .als

- MIDI-дорожки, аудиодорожки, группы и возвраты, темп, размер, локаторы, цикл, настройки микшера (громкость, панорама, mute, solo, посылы) и их автоматизация.
- Плагины VST2 и VST3 с их состоянием, если тот же плагин установлен. См. [Сторонние плагины](/wiki/plugins/).
- Клипы Session и сцены попадают в сетку клипов вместе с режимом запуска, квантованием, legato, циклом, follow actions и кнопками остановки. Чтобы вместо этого разместить их в Playlist, по одному разделу на сцену, измените `Клипы сессии из сетов Live` в `Опции › Общие настройки...`.
- Огибающие MIDI-клипов (клиповая автоматизация Live) как линии событий паттерна клипа. Огибающие неконвертируемых устройств перечислены в отчёте.
- Ноты за границами клипа. Клип, играющий один раз, сохраняет их, поэтому они возвращаются, когда вы двигаете границы, и при повторном экспорте сета.
- Варп-маркеры.

## Экспорт в .als

1. Выберите `Файл › Экспорт › Сет Ableton Live (.als)...`.
2. В поле `Сохранить для` выберите `Live 12` или `Live 11 (открывается и в Live 12)`.
3. В разделе `Сэмплы` выберите: копировать сэмплы в папку проекта сета или ссылаться на них там, где они лежат.
4. Выберите папку. Сет сохраняется как `<name> Project/<name>.als`.

| Записывается | Не записывается |
|---|---|
| MIDI-дорожка для каждого канала, ноты в виде MIDI-клипов | Собственные инструменты и эффекты LYNX SHARE, кроме Helix, который становится Wavetable. Их дорожки и ноты сохраняются |
| Аудиодорожки с растяжением, транспонированием, усилением, фейдами и режимом варпа | Автоматизация параметров эффектов |
| Группы, возвраты и посылы | Маршруты между инсертами |
| Плагины VST2 и VST3 с их состоянием | |
| Маркеры, автоматизация громкости, панорамы и темпа | |
| Огибающие MIDI-клипов для громкости, панорамы и посылов дорожки | |
| Сетка клипов в виде клипов Session и сцен, рэки и Drum Rack | |

Отчёт после экспорта перечисляет, что было пропущено.

## Устройства Live и во что они превращаются

Когда вы открываете сет `.als`, каждое устройство Live ищется в этой таблице. Настройки и автоматизация устройства переходят там, где это указано в таблице; отчёт об импорте перечисляет всё, что было пропущено.

| Устройство Live | Чем становится в LYNX SHARE |
|---|---|
| Simpler, Sampler | Канал Sampler со своими зонами, огибающими, фильтром и циклом |
| Drum Rack, Instrument Rack, Audio Effect Rack | Drum Rack, Instrument Rack и Audio Effect Rack, с цепочками и макросами |
| Operator | Tetra |
| Wavetable | Helix |
| Meld | Braid |
| Drift | Встроенный Synth |
| EQ Eight | Facet EQ |
| EQ Three | Prism Multiband (3 полосы) |
| Channel EQ | EQ |
| Utility | Utility |
| Delay, Echo | Echoform |
| Grain Delay | Echoform в режиме Pitch |
| Reverb | Atrium |
| Hybrid Reverb | Audio Effect Rack из Atrium (Halo для Shimmer), Fruity Convolver, Facet EQ и Utility |
| Compressor | Crest Compressor (Sentry Gate в режиме Expand) |
| Glue Compressor | Crest Compressor, стиль Bus |
| Multiband Dynamics | Prism Multiband |
| Limiter | Apex Limiter |
| Gate | Sentry Gate |
| Saturator | Ember Saturator |
| Overdrive | Distortion |
| Amp | Fret Channel (приближённо) |
| Cabinet | Facet EQ (приближённо) |
| Pedal, Dynamic Tube | Ember Saturator (приближённо) |
| Drum Buss | Anvil Bus |
| Roar | Audio Effect Rack из Ember Saturator или Lo-fi, Filter, Facet EQ, Crest Compressor и Utility |
| Auto Filter, Auto Filter Legacy | Filter с Peak Controller для его LFO или следящего за огибающей |
| Chorus-Ensemble, Chorus Legacy | Chorus |
| Auto Pan-Tremolo | Auto-pan (приближённо) |
| Auto Pan Legacy | Auto-pan, когда он используется как панорамер |
| Phaser-Flanger | Fruity Phaser, Fruity Flanger или Orbit (Doubler), в зависимости от режима |
| Spectrum | Wave Candy |
| Redux | Lo-fi |
| Erosion, Erosion Legacy | Corrode |
| Vinyl Distortion | Platter |
| Corpus | Soundboard |
| Spectral Time | Timeprism |
| Spectral Resonator | Harmonia |
| Looper | Пустой Edison или заглушённый Utility |
| Arpeggiator | Арпеджиатор канала |
| Chord, Pitch, Velocity, Note Length | Записываются в ноты клипов |
| MIDI Effect Rack | Его устройства как на дорожке или запись в ноты |
| Плагины VST, VST3 и AU | Тот же плагин с сохранённым состоянием |

Для этих устройств Live соответствия пока нет. Они отбрасываются, и отчёт об импорте их перечисляет: Analog, Electric, Tension, Collision, Impulse, Drum Sampler, External Instrument, Beat Repeat, Vocoder, Auto Shift, Shifter, Resonators, Redux Legacy, Filter Delay, Tuner, External Audio Effect, старые Phaser, Flanger и Frequency Shifter, MIDI-эффекты Scale, Random и CC Control, а также устройства Max for Live. Отброшенный инструмент оставляет на своей дорожке встроенный Synth, так что ноты продолжают играть.

## Что стоит знать

- Многие собственные устройства Live приходят как собственные устройства LYNX SHARE, со своими настройками и автоматизацией: EQ Eight, EQ Three, Channel EQ, Compressor, Glue Compressor, Multiband Dynamics, Limiter, Gate, Utility, Reverb, Hybrid Reverb, Delay, Echo, Grain Delay, Auto Filter, Saturator, Overdrive, Roar, Erosion, Vinyl Distortion, Corpus, Chorus-Ensemble, Redux, Auto Pan, Drum Buss, Spectral Time, Spectral Resonator, Looper, Simpler, Sampler, Drift, Operator, Wavetable и Meld, а также, приближённо, Amp, Cabinet, Pedal, Dynamic Tube, Auto Pan-Tremolo и Phaser-Flanger. Остальные отбрасываются и перечисляются в отчёте об импорте.
- Рэки инструментов и аудиоэффектов приходят со своими цепочками, зонами и макросами, а Drum Rack становится Drum Rack LYNX SHARE. Arpeggiator из Live становится арпеджиатором канала. Pitch, Velocity, Chord, Note Length и рэки MIDI-эффектов записываются в ноты.
- Отчёт об импорте перечисляет, что было пропущено.
- В Device View рэк показывает устройства своих цепочек прямо в строке, а режим Macro Map (кнопки `Map` рэка) отдаёт параметр устройства макросу, как в Live.
- У микшера Session есть переключатель Solo / Cue из Live, с `Cue Out` для ваших наушников и `Громкость Cue`.
- Live обрезает перекрывающиеся аудиоклипы в экспортированном сете.
- Варп-маркеры из сета Live сохраняются при импорте и записываются обратно при экспорте.

## Связанные страницы

- [Playlist](/wiki/playlist/)
- [Раскладки](/wiki/layouts/)
- [Импорт проектов](/wiki/importing-projects/)
- [Форматы файлов](/wiki/file-formats/)
- [Две рабочие схемы в одной программе](/why/#workflows)
- [Learn: уроки](/learn/)
