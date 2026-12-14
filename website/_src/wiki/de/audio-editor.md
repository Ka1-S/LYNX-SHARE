---
source: 70af28b5b5
review: machine-translated, native review due in 0.1.36 (round 190yq)
---
Der Audio-Editor zeigt ein Stück Audio als Wellenform oder als Spektrogramm. Seine Funktionen folgen dem Edison von FL Studio. Du wählst einen Teil aus, bearbeitest ihn und sendest das Ergebnis an die [Playlist](/wiki/playlist/) oder an einen Sampler-Kanal. Deine Änderungen bleiben im Editor, bis du sie sendest oder speicherst.

## Öffnen

| Wo | Was sich öffnet |
|---|---|
| `Ansicht › Audio-Editor` | Das Sample des gewählten Sampler-Kanals, oder ein leerer Editor, wenn kein Sample-Kanal gewählt ist. Es gibt kein Standardkürzel; lege eines im Manager für [Shortcuts](/wiki/shortcuts/) fest (`Audio-Editor öffnen`) |
| `Bearbeiten › Audio-Editor...` | Ein leerer Editor, zum Aufnehmen oder zum Öffnen einer Datei |
| Channel Rack, Rechtsklick auf den Namen eines Sampler-Kanals › `Sample im Audio-Editor bearbeiten...` | Das Sample dieses Kanals |
| Sampler-Seite, Rechtsklick auf die Wellenform › `Im Audio-Editor bearbeiten` | Das Sample dieses Kanals. Siehe [Channel settings](/wiki/channel-settings/) |
| Playlist, Menü eines Audioclips › `Sample bearbeiten` | Das Sample des Clips |
| Browser, Menü eines Samples › `Im Audio-Editor bearbeiten...` | Diese Datei |
| Mixer, Menü eines Inserts › `Audio-Editor (dieses Insert aufnehmen)...` | Ein Editor, der für die Aufnahme dieses Inserts eingerichtet ist |
| Menü des Aufnahme-Buttons › `In den Audio-Editor aufnehmen...` | Ein leerer Editor |

Im Clip-Launch-Layout öffnet der Button `Bearbeiten` in der Clip-Ansicht eines Audioclips das Sample im Editor-Fenster.

## Auswählen

1. Ziehe über die Wellenform, um einen Teil auszuwählen.
2. `Shift`+Klick verschiebt die nähere Kante der Auswahl an die Klickstelle.
3. `Ctrl`+Klick setzt den Cursor, ohne eine Auswahl zu erstellen.
4. Doppelklick wählt die Region unter der Maus aus. Ist dort keine Region, wählt er die Strecke zwischen den umliegenden Markern oder alles.
5. `Ctrl+A` wählt alles aus. `Esc` hebt die Auswahl auf.

Die Werkzeuge wirken auf die Auswahl, oder auf das gesamte Audio, wenn nichts ausgewählt ist. `Ausschneiden`, `Delete`, `Zuschneiden` und `Stille` brauchen eine Auswahl.

Das Mausrad zoomt um die Maus herum, `Shift`+Mausrad scrollt. `Ansicht › Mausrad scrollt (LYNX)` vertauscht das: Das Mausrad scrollt und `Ctrl`+Mausrad zoomt.

## Das Edit-Menü

Der Menü-Button des Editors hat `Datei`, `Format`, `Bearbeiten`, `Auswählen`, `Tools`, `Regionen`, `Ansicht`, `Raster` und `Aufnahme`. Die meisten Edit-Einträge erreichst du per Rechtsklick auf die Wellenform.

| Eintrag | Was er tut |
|---|---|
| `Ausschneiden`, `Kopieren` | Schneidet die Auswahl aus oder kopiert sie |
| `Einfügen (einschieben)` | Fügt die Zwischenablage am Cursor ein |
| `Einfügen (ersetzen)` | Ersetzt die Auswahl durch die Zwischenablage |
| `Einfügen (mischen)` | Mischt die Zwischenablage ins Audio |
| `Einfügen mit Stretching` | Passt die Zwischenablage an die Länge der Auswahl an |
| `Delete` | Entfernt die Auswahl |
| `Leeren (Stille)` | Macht die Auswahl stumm |
| `Zuschneiden (Auswahl behalten)` | Behält nur die Auswahl (`Ctrl+Del`, wie in Edison) |
| `Stille einfügen...` | Fügt am Cursor Stille ein (`Ins`, wie in Edison) |
| `Klickfreie (weiche) Bearbeitung` | Schneidet, löscht, trimmt, fügt ein und macht stumm ohne Klicks an den Rändern |

Das Menü hat außerdem `Einfügen mischen (Hüllkurve)`, `Einfügen mischen (spektral)...`, `Einfügen ersetzen (Drum)`, `Auswahl an einen neuen Sampler-Kanal senden` und `Den Teil nach dem Loop löschen`.

## Werkzeuge und Toolbar

Das Menü `Tools` ist gegliedert in `Hüllkurve`, `Amp`, `Wellenform`, `Zeit`, `Kanäle`, `Synthese`, `Skripte`, `Noise-Gating`, `Spektral`, `Regionen` und `Analyse`. Es enthält unter anderem `Amp...`, `Normalisieren`, `Einblenden`, `Ausblenden`, `Fade-Kurve`, `Rückwärts`, `Time-Stretching / Pitch-Shifting...`, `Resampling...`, `Bereinigen (Entrauschen)...`, `Equalizer...`, `Faltungshall...` und `In MIDI umwandeln`.

Die Toolbar hat Buttons für die häufigen Bearbeitungen: `Ausschneiden`, `Kopieren`, `Einfügen`, `Delete`, `Zuschneiden`, `Stille`, `Einblenden`, `Ausblenden`, die Fade-Kurve, `Normalisieren`, `Amp...`, `Rückwärts`, `Invertieren`, `Mitte`, `Stretching...`, `Resampling...`, `Marker`, `Region` und `Loop setzen`.

Ein Werkzeug mit Einstellungen öffnet ein eigenes Fenster mit `Reset`, `Vorschau`, `Übernehmen` und `Abbrechen`. `Übernehmen` ergibt einen Undo-Schritt.

## Rückgängig

Der Editor hat eine eigene Undo-Liste, getrennt von der des Projekts. `Ctrl+Z` macht die Schritte des Editors rückgängig und `Ctrl+Y` stellt sie wieder her. Der Button `Rückgängig-Verlauf` listet sie auf.

Wenn du einen Editor mit nicht gesendeten Änderungen schließt, fragt er zuerst nach: `An Kanal senden` (oder `Speichern unter...`), `Verwerfen` oder `Abbrechen`.

## Das Ergebnis senden

Der Button `Senden` hat:

| Eintrag | Was er tut |
|---|---|
| `Als Audioclip an die Playlist senden` | Legt das Audio auf die Playlist |
| `An den ausgewählten Kanal senden` | Gibt das Audio an den gewählten Sampler-Kanal |
| `An einen neuen Sampler-Kanal senden` | Erstellt einen neuen Kanal mit dem Audio |
| `Auswahl an einen neuen Sampler-Kanal senden` | Dasselbe, nur mit der Auswahl |
| `Replace the sample of "..."` | Gibt das Audio an den Kanal zurück, aus dem es kam |

`Datei › Als WAV speichern` speichert es als 16-Bit-, 24-Bit- oder 32-Bit-Float-Datei. Mit dem Zieh-Button ziehst du die Auswahl oder das gesamte Audio in die Playlist oder ins Channel Rack.

## Eine Datei ablegen

Ziehe eine Audiodatei aus dem [Browser](/wiki/browser/) oder deinem System auf den Editor. Solange du sie über der Wellenform hältst, wird die Wellenform umrandet und zeigt, was das Ablegen bewirkt.

- Ein leerer Editor öffnet die Datei.
- Über vorhandenem Audio ersetzt die Datei es. Das ist ein Undo-Schritt, also holt `Ctrl+Z` das alte Audio zurück.
- Halte beim Ablegen `Ctrl` gedrückt, um die Datei stattdessen am Cursor einzufügen.

## Tasten

Diese gelten, solange der Editor den Fokus hat.

| Taste | Was sie tut |
|---|---|
| `Space` | Wiedergabe oder Stopp |
| `R` | Aufnahme |
| `Del` | Auswahl löschen |
| `Ctrl+Del` | Trim: nur die Auswahl behalten |
| `Ins` | Stille am Cursor einfügen |
| `Ctrl+X` / `Ctrl+C` / `Ctrl+V` | Ausschneiden, kopieren, einfügen |
| `Ctrl+Z` / `Ctrl+Y` | Rückgängig, wiederherstellen |
| `Ctrl+S` | Als WAV speichern |
| `Home` / `End` | Cursor an den Anfang oder ans Ende |
| `M` | Marker am Cursor hinzufügen |
| `L` | Wiedergabe als Loop |
| `S` | Wellenform oder Spektrogramm |
| `E` | Was die Maus bearbeitet: die Wellenform oder eine Hüllkurve |
| `C` | Klickfreies Bearbeiten ein oder aus |
| `F` | Ganz herauszoomen |
| `+` / `-` | Hinein- oder herauszoomen |
| `1` bis `5` | Snap-Modus |
| `F2` | Sample-Eigenschaften |

## Siehe auch

- [Aufnahme](/wiki/recording/)
- [Channel settings](/wiki/channel-settings/)
- [Playlist](/wiki/playlist/)
- [Undo history](/wiki/undo-history/)
