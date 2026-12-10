---
source: 3fa28e09e2
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
LYNX SHARE может работать и без открытия окна. Одна опция рендерит проект в аудио, другие конвертируют его в проект FL Studio или сет Ableton Live, а несколько нужны для тестирования. Собственные проверки проекта используют те же опции.

Программа называется `LYNX.exe` в Windows и `LYNX` в macOS и Linux. В macOS полный путь — `/Applications/LYNX.app/Contents/MacOS/LYNX`. Опции одинаковы во всех системах.

## Рендер проекта в файл

1. Откройте терминал в папке с программой. В Windows это папка установки или папка, в которую вы распаковали zip.
2. Выполните `LYNX.exe --export project.flp out.flac`, подставив свои проект и выходной файл.
3. Дождитесь завершения программы. Окно не открывается.
4. Прочитайте `out.flac.txt`, который записывается рядом с выходным файлом. Для импортированного проекта в нем перечислено, что было конвертировано, приближено и пропущено, а также какие плагины найдены или отсутствуют.

## Открытие проекта

```
LYNX.exe project.lynx
```

Запускает LYNX SHARE с окном и открывает файл. Принимаются `.lynx`, `.flp`, `.als`, `.flm`, `.dawproject`, `.band`, `.blx`, `.zip` и `.mid`. Относительный путь отсчитывается от текущей папки.

```
LYNX.exe --no-plugins project.lynx
```

Открывает проект `.lynx` без загрузки его сторонних плагинов, как это делает `Файл › Открыть без сторонних плагинов...`. Каждый плагин сохраняет свои настройки. Используйте это для проекта, который плагин не дает открыть.

## Опции для повседневной работы

| Опция | Что делает |
|---|---|
| `--safe-mode` | Запускает программу в безопасном режиме: пустой проект, без стартовой страницы, без сохранённого положения окна и раскладки панелей и без сканирования плагинов. См. [Устранение неполадок](/wiki/troubleshooting/) |
| `--export <project> <out>` | Рендерит всю песню вместе с хвостом, как окно экспорта. Расширение `<out>` выбирает формат: `.wav` (24 бита), `.flac`, `.ogg`, `.mp3` (320 кбит/с), `.aif` / `.aiff` (24 бита) или `.m4a` (192 кбит/с, не в Linux) |
| `--export ... --pattern` | Рендерит только текущий паттерн |
| `--export ... --insert N` | Рендерит только выход инсерта N в Mixer |
| `--export ... --rate N` | Рендерит с другой частотой дискретизации, в Гц |
| `--stems <project> <base.wav>` | Записывает по одному WAV на каждый инсерт Mixer, в котором есть каналы: `base - 1.wav`, `base - 2.wav` и так далее |
| `--export-flp <project> <out.flp>` | Записывает проект FL Studio. Если указать `out.zip`, записывает zip-пакет с лупом |
| `--export-flp ... --substitute` | Заменяет плагины, существующие только в LYNX, ближайшим плагином FL вместо рендера в аудио |
| `--export-flm <project> <out.flm>` | Записывает проект FL Studio Mobile и копирует сэмплы в папку `<name> Samples` рядом |
| `--export-als <project> <folder>` | Записывает сет Ableton Live в `<folder>/<name> Project/<name>.als` для Live 12 |
| `--export-als ... --live11` | Записывает сет для Live 11 |
| `--export-dawproject <project> <out.dawproject>` | Записывает файл DAWproject, как `Файл › Экспорт › DAWproject (.dawproject)...` |
| `--export-bundle <project> <folder>` | Записывает в папку пакет `Файл › Экспорт › Для других приложений...` |
| `--export-bundle ... --zip` | Упаковывает папку в zip. Вместо нее остается `<folder>.zip` |
| `--export-bundle ... --no-mixdown` | Оставляет микс-даун вне пакета |
| `--devices <report.txt>` | Перечисляет типы аудиодрайверов и устройства этого компьютера |
| `--showcase <out.lynx>` | Записывает демонстрационный проект LYNX SHARE |
| `--lang <id>` | Использует другой язык интерфейса на время этого запуска, например `--lang pt-BR` |
| `--menu-entry on` или `выкл.` | Только для Linux AppImage: добавляет LYNX SHARE в меню приложений или убирает его |

`--export-flp`, `--export-flm` и `--export-dawproject` принимают любой проект, который открывает `Файл › Открыть...`: `.lynx`, `.flp`, `.als`, `.flm`, `.dawproject`, `.band`, `.blx` и трекерные модули (`.mod`, `.xm`, `.s3m`, `.it`). `--export-als` принимает то же, кроме `.dawproject`. `--export` принимает `.lynx`, `.flp`, `.als` или трекерный модуль, а `--stems` и `--export-bundle` принимают `.lynx`, `.flp` или `.als`.

Примеры:

```
LYNX.exe --export song.lynx song.wav
LYNX.exe --export song.lynx drums.wav --insert 1
LYNX.exe --stems song.lynx song.wav
LYNX.exe --export-flp song.lynx song.flp
LYNX.exe --export-als song.lynx out-folder --live11
LYNX.exe --export-bundle song.lynx out-folder --zip
LYNX.exe --devices devices.txt
LYNX --lang de
```

## Опции для тестирования

Они нужны для проверки самого LYNX SHARE. Их полезно приложить к отчету об ошибке.

| Опция | Что делает |
|---|---|
| `--selftest <report.txt> [demo.lynx]` | Запускает самотест без аудиоустройства. В конце отчета стоит `result=OK`, если тест пройден |
| `--snapshot <prefix> [project]` | Рисует интерфейс и его окна в файлы PNG с именами, начинающимися с префикса. Картинки в этой wiki сделаны именно так |
| `--render <project> <out.wav> <seconds>` | Рендерит указанное число секунд текущего паттерна в 24-битный WAV |
| `--plugintest <plugin> <report.txt>` | Загружает и тестирует один плагин VST3 или CLAP |
| `--sandboxtest <plugin> <report.txt>` | Тестирует плагин в отдельном процессе, в том числе зависший |
| `--scantest <folder> <report.txt>` | Сканирует папку на плагины в отдельных процессах |
| `--fldb <report.txt> [project.flp]` | Сообщает о найденной здесь установке FL Studio, ее базе плагинов и о том, какие плагины проекта нашли соответствие |
| `--devicetest <type> <device> <report.txt>` | Открывает аудиодрайвер на одну секунду тишины и сообщает результат |
| `--uiperf <project> <report.txt>` | Измеряет время отрисовки Mixer, Playlist и Channel Rack |

Примеры:

```
LYNX.exe --selftest report.txt
LYNX.exe --snapshot shots/s project.lynx
LYNX --devicetest PipeWire "System default" out.txt
```

## Что стоит знать

- Результаты записываются в файлы, а не выводятся в терминал. `--export` пишет `<out>.txt`, `--export-flp` пишет `<out.flp>.txt`, `--export-als` пишет `export-als.txt` в папке, `--export-bundle` пишет `export-bundle.txt` в папке, `--export-dawproject` пишет `<out.dawproject>.txt`, а `--stems` пишет `<base.wav>.txt`.
- Программа читает стандартный ввод. В цикле оболочки добавляйте `< /dev/null` к каждому вызову.
- `--snapshot` рисует в 1280x720, если переменная окружения `LYNX_SNAPSHOT_SIZE` не задает другое значение, например `1920x1080`.
- `--lang` принимает идентификаторы языков из списка в `Опции › Общие настройки...`, такие как `en`, `pt-BR`, `de`, `es`, `fr` или `ja`. Неизвестный идентификатор игнорируется.
- `--export` использует тот же путь рендера, что и окно экспорта, но не поддерживает остальные опции окна. Для дизеринга, разрядности или нормализации пользуйтесь окном.
- В исходном коде гораздо больше тестовых опций. Они внутренние и могут меняться от версии к версии.

## См. также

- [Экспорт](/wiki/exporting/)
- [Форматы файлов](/wiki/file-formats/)
- [Сборка из исходников](/wiki/build-from-source/)
- [Устранение неполадок](/wiki/troubleshooting/)
- [Удалённый API](/wiki/remote-api/)
