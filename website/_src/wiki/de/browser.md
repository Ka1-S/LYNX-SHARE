---
source: 39fa82e8c1
---
![Der Browser links mit seinen drei Reitern, dem Suchfeld, dem Ordnerbaum und der Vorschauleiste](/assets/img/wiki/browser-tree.webp)

Der Browser listet deine Sample-Ordner, den Inhalt des aktuellen Projekts und die Plugins auf, die LYNX SHARE kennt. Mit `Alt+F8` blendest du ihn ein oder aus. `F8` allein öffnet die Plugin-Auswahl, eine eigene Vollbildansicht aller Instrumente und Effekte.

## Ein Sample ins Projekt laden

1. Drücke `Alt+F8`, um den Browser anzuzeigen.
2. Klicke im Reiter `ALLE` auf einen Ordner, um ihn zu öffnen.
3. Klicke auf eine Audiodatei, um sie anzuhören. Mit `Up` und `Down` gehst du durch die Dateien und hörst jede vor.
4. Ziehe die Datei auf das [Channel Rack](/wiki/channel-rack/), um einen neuen Kanal mit dem Sample zu erhalten, oder klicke sie mit rechts an und wähle `In einem neuen Kanal öffnen`.
5. Oder ziehe die Datei auf die [Playlist](/wiki/playlist/), um einen Audioclip zu erhalten.

## Reiter

| Reiter | Zeigt |
|---|---|
| ALL | Das aktuelle Projekt, die Plugin-Datenbank und jeden Sample-Ordner |
| PROJEKT | Nur das, was das aktuelle Projekt verwendet: Patterns, Effekte, Generatoren, Automation, Audiodateien |
| FAVORITEN | Die Dateien und Ordner, die du mit einem Stern markiert hast (Rechtsklick, dann `Favorit`) |

## Durchsuchen und vorhören

- Klicke auf einen Ordner, um ihn zu öffnen oder zu schließen. Mit Rechtsklick öffnest du ein Menü (alle zuklappen, im Dateimanager anzeigen).
- Klicke auf eine Audiodatei, um sie anzuhören. Die Vorschauleiste unter der Liste zeigt ihre Wellenform. Klicke auf die Leiste, um die Datei noch einmal zu hören, oder ziehe von ihr, als wäre sie die Datei selbst.
- Das Feld über der Vorschauleiste zeigt Datum, Größe und Pfad der gewählten Datei.
- Jede Audiodatei, die LYNX SHARE laden kann, wird aufgelistet: WAV, AIFF, FLAC, OGG, Opus, WebM- / Matroska-Audio, MP3, WavPack, M4A und AAC. Der Filter `Audio` und das Menü Dateitypen nutzen dieselbe Liste.

## Ein Sample verwenden

| Aktion | Was sie bewirkt |
|---|---|
| Doppelklick | Hört die Datei erneut vor, wie in FL Studio. Mit dem LYNX-Extra `Doppelklick auf ein Sample im Browser fügt es in einem neuen Kanal hinzu (LYNX)` fügt er einen neuen Kanal mit dem Sample hinzu, im Clip-launch-Layout immer |
| Rechtsklick › `In einem neuen Kanal öffnen` | Neuer Kanal mit dem Sample |
| Auf das Channel Rack ziehen | Neuer Kanal, oder auf eine Zeile ziehen, um es dort zu laden |
| Auf die Playlist ziehen | Audioclip |
| `Enter` | Lädt die Datei in den gewählten Kanal |
| `Shift+Up` / `Shift+Down` | Springt zur vorherigen oder nächsten Datei und lädt sie in den gewählten Kanal |

Mit der letzten Aktion kannst du verschiedene Samples direkt an Ort und Stelle probehören, während das Pattern läuft.

Das Rechtsklick-Menü eines Samples hat außerdem `Als Audioclip an die Playlist senden`, `In neuem Sampler-Kanal öffnen`, `In neuem Fruity-Granulizer-Kanal öffnen`, `In neuem Fruity-Slicer-Kanal öffnen`, `In neuem Slicex-Kanal öffnen` und `Sample analysieren...` (siehe unten).

## Andere Dateitypen

- **Projekt**: Doppelklick öffnet es.
- **MIDI-Datei**: Doppelklick öffnet sie als Projekt.
- **SoundFont oder SFZ**: Klick hört sie vor, Doppelklick erzeugt einen LYNX-Soundfont-Kanal (oder lädt sie in den gewählten). Bei einer `.sf2` oder `.sf3` öffnet Rechtsklick › `In DirectWave öffnen` das Preset als neuen DirectWave-Kanal, und `An das ausgewählte DirectWave senden` lädt es in den gewählten DirectWave-Kanal.
- **DirectWave-, GigaStudio- oder Kontakt-Instrument** (`.dwp`, `.dwb`, `.gig`, ungeschütztes `.nki`): Ein Doppelklick oder Rechtsklick › `In einem neuen Kanal öffnen` erzeugt damit einen DirectWave-Kanal, und `An den ausgewählten Kanal senden` lädt es in den gewählten DirectWave-Kanal. Eine `.gig` mit mehreren Instrumenten fragt, welches du willst. Geschützte Kontakt-Bibliotheken werden abgelehnt.
- **Mixer-Preset**: Doppelklick lädt es auf die gewählten Mixer-Inserts, oder ziehe es auf ein Insert.
- **Effekt-Preset**: Ziehe es auf ein Mixer-Insert.

## Plugin-Datenbank

Der Eintrag Plugin-Datenbank listet die eingebauten Instrumente und Effekte von LYNX SHARE und die installierten Plugins. `Shift+F8` springt dorthin.

- Doppelklicke ein Instrument, um es als neuen Kanal hinzuzufügen, oder ziehe es auf das Channel Rack.
- Doppelklicke einen Effekt, um ihn zum gewählten [Mixer](/wiki/mixer/)-Insert hinzuzufügen, oder ziehe ihn auf ein Insert oder einen Effekt-Slot.
- Klicke mit rechts auf ein Plugin und wähle `Umbenennen...`, um es umzubenennen. Dafür gibt es standardmäßig keine Taste: `F2` ist in FL Studio die Taste für den vorherigen Suchtreffer.
- Klicke mit rechts auf ein Plugin und wähle `In Ordner verschieben`, um Plugins in Ordner zu sortieren. Das Slot-Menü des Mixers und das Hinzufügen-Menü des Channel Racks listen dann jeden obersten Ordner auf.

## Ein Sample analysieren

![Das Fenster Sample analysieren: Tempo, Tonart, Länge in Takten und Lautheit eines Loops, mit Knöpfen, um sie im Projekt zu verwenden](/assets/img/wiki/analyse-sample.webp)

`Tools › Sample analysieren...` öffnet ein Panel, das eine Audiodatei liest und dir sagt, wie du sie im Projekt verwenden kannst. Es öffnet sich auch über das Rechtsklick-Menü eines Samples im Browser, das Menü eines Audioclips in der Playlist, das Menü eines Kanals im Channel Rack und die Schaltfläche `Analysieren` eines neuesten Downloads. Ziehe eine Datei oder einen Link auf das Panel oder klicke auf `Datei öffnen...`.

| Zeile | Was sie zeigt |
|---|---|
| `Tempo` | Das Tempo in BPM und wie sicher die Messung ist, aus den Tempodaten der Datei, ihrem Namen oder ihrem Audio. ÷2 und ×2 korrigieren eine Messung mit halbem oder doppeltem Tempo |
| `Tonart` | Die Tonart mit ihrem Camelot-Code und ihrer Paralleltonart sowie Key und Scale, die du in NewTone oder Auto-Tune einstellst |
| `Länge` | Die Länge in Takten beim Tempo des Projekts und beim eigenen Tempo der Datei |
| `Lautheit` | Die integrierte Lautheit (LUFS) und der True Peak |

- `Im Projekt verwenden` setzt Tempo und Tonart des Projekts auf die des Samples (die angehakten; je ein Rückgängig-Schritt).
- `An das Projekttempo anpassen` warpt den Clip auf das Projekttempo, bei eigener Tonhöhe (Auto-warp). Eine Datei kommt zuerst in die Playlist.
- Ziehe die Wellenform in die Playlist oder das Channel Rack, oder nutze `An die Playlist senden`, `Im Audio-Editor bearbeiten...`, `Notizen...` (In MIDI umwandeln) und, für einen Playlist-Clip, `Stems...`.

Die Analyse läuft im Hintergrund und wird für jede Datei gespeichert, sodass beim erneuten Öffnen die Werte sofort erscheinen.

## Neueste Downloads

Der Eintrag `Neueste Downloads` nach der Plugin-Datenbank listet die Audiodateien, die in den letzten 30 Tagen in deinem Downloads-Ordner angekommen sind, die neuesten zuerst, und die Dateien, die `Audio von einem Link holen...` gespeichert hat. Unfertige Downloads fehlen. Zeige auf eine Datei und klicke auf `Analysieren`, um sie im Analyse-Panel zu öffnen.

Der Ordner wird erst beobachtet, nachdem du den Eintrag zum ersten Mal geöffnet hast, über die Änderungsmeldungen des Systems. Kommt eine neue Audiodatei an, bietet ein Hinweis an, sie zu analysieren. Klicke den Eintrag mit rechts an für `Downloads-Ordner öffnen`, `LYNX-Ordner Downloaded öffnen`, `Audio von einem Link holen...` und `Hide Recent downloads (Settings › LYNX extras)`. Der Schalter ist `Neueste Downloads im Browser (LYNX)` in den LYNX-Extras, standardmäßig an.

## Audio von einem Link holen

`Tools › Audio von einem Link holen...`, das Feld `Von einem Link holen` des Analyse-Panels oder ein auf das Panel gezogener Link speichert eine Datei aus dem Web in `Documents/LYNX/Downloaded`, listet sie unter Neueste Downloads auf und analysiert sie.

- Es nimmt direkte Links zu Audiodateien (`.wav`, `.mp3`, `.flac`, `.ogg`, `.m4a` und die anderen Audiotypen) und Einträge des Internet Archive, wobei es die erste Original-Audiodatei des Eintrags wählt.
- Alles andere wird abgelehnt: Lade es stattdessen mit deinem Browser herunter, und LYNX SHARE listet es unter Neueste Downloads auf.
- Eine Datei, die sich als kein Audio herausstellt, wird gelöscht. Im Offline-Modus wird nichts geholt, und nichts wird überschrieben.

Hole und nutze nur Audio, an dem du die Rechte hast: Du bist dafür und für die Einhaltung der Bedingungen der Website verantwortlich.

## Der Reiter PROJEKT

Die hier gelisteten Patterns kannst du anklicken, um sie zum aktuellen Pattern zu machen, doppelklicken, um sie im [Piano Roll](/wiki/piano-roll/) zu öffnen, oder in die Playlist ziehen. Der Abschnitt des aktuellen Projekts listet auch den Rückgängig-Verlauf: Klicke auf einen Schritt, um dorthin zurückzugehen.

## Suche

Drücke `Ctrl+F`, um den Cursor ins Suchfeld zu setzen. Gesucht wird im gewählten Ordner (oder in allen Ordnern) und darunter. Im Reiter PROJEKT durchsucht sie die Elemente des Projekts.

Alle Wörter müssen passen. Das Feld versteht außerdem `OR`, ein Minuszeichen zum Ausschließen eines Worts und Platzhalter mit `*`:

```
kick -loop
snare OR clap
hat*.wav
```

Die Ordner werden im Hintergrund indiziert. `Suchindex aktualisieren` im Menü des Browsers baut den Index neu auf.

## Deine eigenen Ordner

Mit `Ordner hinzufügen` in der Ordnerliste des Browsers fügst du einen Ordner mit Samples, Projekten oder SoundFonts hinzu. Unter `Optionen › Dateieinstellungen (Suchordner)` findest du die Suchordner.

## Tasten

Die Pfeiltasten, `Enter`, `F2` und `F3` funktionieren nur, wenn der Browser den Fokus hat.

| Befehl | Taste | Was sie bewirkt |
|---|---|---|
| Browser anzeigen | `Alt+F8` | Blendet den Browser ein oder aus |
| Plugin-Auswahl | `F8` | Öffnet die Plugin-Auswahl im Vollbild |
| Plugin-Datenbank | `Shift+F8` | Springt zum Eintrag Plugin-Datenbank |
| Suche | `Ctrl+F` | Setzt den Cursor ins Suchfeld |
| Weitergehen und vorhören | `Up` / `Down` | Wählt die vorherige oder nächste Datei und spielt sie ab |
| Ordner schließen | `Left` | Schließt einen Ordner oder springt zu dessen übergeordnetem Ordner |
| Ordner öffnen | `Right` | Öffnet einen Ordner |
| Laden | `Enter` | Lädt die Datei in den gewählten Kanal |
| Weitergehen und laden | `Shift+Up` / `Shift+Down` | Springt zur vorherigen oder nächsten Datei und lädt sie in den gewählten Kanal |
| Vorheriger Suchtreffer | `F2` / `Shift+F3` | Wählt das vorherige Element, das zur Suche passt |
| Nächster Suchtreffer | `F3` | Wählt das nächste Element, das zur Suche passt |
| Struktur einklappen | `Ctrl+Up` | Schließt alle Ordner |

## Gut zu wissen

- Einen Ordner aus der Liste zu entfernen, löscht ihn nicht von der Festplatte.
- `F8` und `Alt+F8` sind zwei verschiedene Dinge. `F8` ist die Plugin-Auswahl, `Alt+F8` ist der Browser.
- Suchergebnisse stammen aus einem Index, der im Hintergrund aufgebaut wird. `Suchindex aktualisieren` im Menü des Browsers baut ihn neu auf.
- `Enter` lädt die Datei in den gewählten Kanal. Ein Doppelklick auf ein Sample hört es nur vor, außer das LYNX-Extra `Doppelklick auf ein Sample im Browser fügt es in einem neuen Kanal hinzu (LYNX)` ist an (das Clip-launch-Layout fügt es immer hinzu).

## Verwandt

- [Channel Rack](/wiki/channel-rack/)
- [Plugins von Drittanbietern](/wiki/plugins/)
- [Dateiformate](/wiki/file-formats/)
- [Rückgängig und Verlauf](/wiki/undo-history/)
- [Instrumente und Effekte](/instruments-and-effects/)
