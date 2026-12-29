---
source: d48e28015d
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![Die Seite Allgemein des Einstellungsfensters, mit den Seitenreitern oben](/assets/img/wiki/settings-general.webp)

Das Einstellungsfenster hat neun Seiten: MIDI, Audio, Allgemein, Dateien, Theme, Projekt und Info in der Reihenfolge von FL Studio, danach die eigenen Seiten Ableton Link und LYNX extras. Eine Version mit dem Downloader hat zusätzlich die Seite Downloader. Projekt und Info gehören zum geöffneten Projekt und werden mit ihm gespeichert; die anderen Seiten gehören zum Programm. Jede Seite hat oben im Menü `Optionen` einen eigenen Eintrag.

## Eine Einstellung ändern

1. Öffne das Menü `Optionen` und wähle eine Seite, zum Beispiel `Allgemeine Einstellungen...`.
2. Klicke oben auf einen anderen Reiter, um zu einer anderen Seite zu wechseln.
3. Ändere die Einstellung. Sie gilt sofort, außer Sprache und Oberflächenschrift, die erst nach einem Neustart von LYNX SHARE gelten.
4. Um eine Seite neu zu beginnen, klicke unten im Fenster auf `Diese Seite zurücksetzen` und bestätige. `Rückgängig` nimmt es einige Sekunden lang zurück. Was das Setup zu deinem macht, bleibt: die Sprache und der Layout-Stil, die Audio- und MIDI-Geräte, die Controller-Verknüpfungen und deine gespeicherten Theme-Presets. Die Seiten Projekt, Info und Dateien haben kein Zurücksetzen.

`F10` öffnet die MIDI-Seite und `F11` die Info-Seite.

## Audio

`Optionen › Audioeinstellungen...`. Treiber, Geräte, Samplerate, Puffergröße und Aufnahme. [Audio einrichten](/wiki/audio-setup/) beschreibt diese Seite. Unter `Aufnahme` bietet `Dateiformat` jetzt auch `WAV 16 Bit (die Abtastrate des Geräts)` an.

## MIDI

![Die MIDI-Seite: Eingabegeräte, Ausgabegeräte mit Master-Sync und externer Sync](/assets/img/wiki/settings-midi.webp)

`Optionen › MIDI-Einstellungen...`

| Einstellung | Was sie tut |
|---|---|
| Eingabegeräte | Jedes Gerät lässt sich ausschalten, kann nur auf einen MIDI-Kanal hören und statt der gewählten einen festen Kanal des Channel Rack spielen |
| `Controller-Typ` | Für jedes Eingabegerät: `Automatisch erkennen`, `Generischer Controller` oder ein Controller-Profil, etwa Mackie Control. Die Zeile daneben nennt den Port, der die Lichter und das Display bekommt |
| `MPE-Controller` | Am Ende der MIDI-Kanalliste eines Geräts. Jede Note kommt mit eigenem Bend, Timbre und Druck. Ein zweites Feld legt die Member-Kanäle fest |
| `Geräteliste aktualisieren` | Sucht erneut nach Geräten und liest deine Controller-Profile neu ein |
| `Ordner für Controller-Profile` | Öffnet den Ordner für deine eigenen Controller-Profile (`*.lynxctl`) |
| `Master-Sync senden` | Sendet MIDI-Clock mit Song Position Pointer oder MIDI Time Code an ein Ausgabegerät. `Versatz (ms)` sendet später oder früher |
| `All Notes Off senden` | Sendet beim Initialisieren und nach einem Export All Notes Off an das Gerät |
| `Sync zu externer Clock` | LYNX SHARE folgt der MIDI-Clock des gewählten Eingangs: Tempo, Start, Continue, Stopp und Position |
| `Velocity` | Für Noten von MIDI-Geräten: wie gespielt, weich, hart oder fest |
| `Kanal des Performance-Modus` | Noten auf diesem Kanal starten im Performance-Modus Playlist-Clips |
| `Song-Marker-Sprung` | Noten auf diesem Kanal springen im Song zu einem Marker, statt zu spielen |
| `Pickup (Übernahmemodus)` | Ein Controller bewegt einen Parameter erst, wenn er dessen aktuellen Wert erreicht hat |
| `Fußpedal steuert Note-Off` | Standardmäßig an: Das Sustain- und das Sostenuto-Pedal halten Noten. Aus, geht das Pedal an die Plugins |
| `Gamecontroller verwenden` | Ein Gamecontroller steuert den Transport und lässt sich wie ein MIDI-Controller verknüpfen. Standardmäßig aus |
| Verknüpfungen | Die Controller-Verknüpfungen dieses Projekts, dann die globalen, mit `Verknüpfung entfernen` und `Alle entfernen` |

## Allgemein

`Optionen › Allgemeine Einstellungen...`

| Einstellung | Was sie tut |
|---|---|
| `Layout-Stil` | Pattern-Layout (Standard), Clip-Launch-Layout oder einfaches Layout |
| `Standardvorlage`, `Projekt beim Start` | Die Vorlage, die mit `Datei › Neu` öffnet, und was beim Start öffnet: `Leeres Projekt`, `Standardvorlage` oder `Zuletzt verwendetes Projekt`. Mit `Datei › Als Vorlage speichern...` fügst du eigene hinzu |
| `Session-Clips aus Live-Sets` | Wohin die Session-Clips eines importierten Live-Sets gehen: ins Clip-Raster oder in die Playlist nach dem Arrangement |
| `Sprache`, `Oberflächen-Schriftart` | Gelten ab dem nächsten Start. Die Schriftenliste zeigt jede Schrift in ihrem eigenen Schriftbild |
| `Oberflächengröße`, `Menüabstand` | Maßstab der ganzen Oberfläche sowie kompakte oder großzügige Menüs |
| `Wellenformen` | Schlicht (die Clipfarbe) oder Spektralfarben, wahlweise mit getrennten Stereokanälen |
| `Notennamen`, `Schwarze Tasten` | Englische, germanische oder Solmisationsnamen, mit Kreuzen oder Bs |
| `Plugin-Stil` | Das Aussehen der eingebauten Plugin-Fenster: automatisch oder ein Stil für alle Plugins |
| `Animationen`, `Animationsrate` | Animationen der Oberfläche und wie oft sich Abspielcursor und Pegelanzeigen bewegen |
| `Langsamere Animation, während LYNX SHARE im Hintergrund ist` | Windows und macOS: Solange ein anderes Programm den Fokus hat, bewegen sich Abspielcursor und Pegelanzeigen höchstens 30-mal pro Sekunde (standardmäßig an; spart CPU) |
| `Mit der GPU zeichnen (Direct2D)` | Schalte es aus, wenn der Grafiktreiber abstürzt oder der Bildschirm flackert |
| Start | Startbildschirm, Startklang und das Suchen nach neuen Plugins im Hintergrund bei jedem Start |
| Bearbeiten | Tastatur-Klavier, Kanal-Editoren offen halten, die Suchzeit merken, gedehnte Pattern-Clips loopen |
| `Alle neuen Plugins ablösen` | An: Das Fenster eines neu hinzugefügten Plugins öffnet sich abgelöst, über den Panels. Aus (Standard): Es öffnet sich angedockt im Hauptfenster |
| `Monophones Malen in der Piano Roll` | An: Das Werkzeug Zeichnen ersetzt die Noten unter jeder neuen Note, und Shift malt darüber. Aus: umgekehrt |
| `Verknüpfte Module automatisch auswählen` | Wenn ein Plugin-Fenster den Fokus bekommt, wird seine Mixerspur gewählt. Standardmäßig an |
| `Vorrang der Schreibmaschinentastatur standardmäßig deaktivieren` | Für Plugins, die du ab dann hinzufügst. Standardmäßig aus |
| `Maximale Rückgängig-Schritte` | 25 bis 1000 |
| `Meldungen verwalten` | Unter `Hinweise und Warnungen`. Angehakte Meldungen werden gezeigt. Nimm bei einer den Haken weg, um ihre Nachfrage zu überspringen |
| Sicherung | Wie oft eine Sicherungskopie gespeichert wird, wie viele pro Projekt behalten werden, und `Sicherungsordner öffnen`. `Beim Speichern eines neuen Projekts nach Name und Ort fragen (FLs Speichern-unter-Fenster)` schaltet das Speichern-unter-Fenster nach `Nicht mehr anzeigen` wieder ein |
| `Plugins in einem separaten Prozess ausführen` | Ein abstürzendes Plugin reißt LYNX SHARE nicht mit. Standardmäßig aus |
| `Fehlende Plugins durch LYNX-SHARE-Entsprechungen ersetzen` | Standardmäßig an. Nutzt ein Projekt ein Fremd-Plugin, das nicht installiert ist, lädt der Ersatz von LYNX SHARE mit passenden Einstellungen, wo es einen gibt. Das Projekt behält das Original-Plugin und nutzt es wieder, sobald es installiert ist |
| `Anzahl offener Plugin-Editoren begrenzen` | Höchstens 25 Plugin-Editor-Fenster bleiben offen. Standardmäßig an |
| `Absturzberichte` | Nach einem Absturz oder Hänger fragen (Standard), immer senden oder nie senden |
| `Automatisch nach Updates suchen` | Die Update-Prüfung beim Start, mit `Jetzt suchen`. Ist die letzte automatische Prüfung fehlgeschlagen, sagt eine Zeile darunter, wann und warum |
| `Offline-Modus (keinerlei Netzwerkverbindung)` | Keine Update-Prüfung, kein Hochladen von Absturzberichten, kein Modell-Download und keine Live-Session, ab dem Moment des Einschaltens und bei jedem Start. Der Fenstertitel zeigt `(offline)`, und Weblinks werden kopiert, statt den Browser zu öffnen. `LYNX_OFFLINE=1` oder `--offline` schalten es für einen Lauf ein |

## Theme

`Optionen › Theme (Farben, Hintergrund)...`

| Einstellung | Was sie tut |
|---|---|
| Theme-Feld | Wählt ein Preset. `Importieren...` und `Exportieren...` lesen und schreiben `.lynxtheme`-Dateien, `Preset speichern...` behält das aktuelle Theme, `Standard-Theme` setzt das Standard-Theme wieder ein |
| `Akzentfarbe`, `Hintergrund`, `Arbeitsbereich` | Die drei Farben eines Themes. Die Arbeitsbereichsfarbe kann automatisch dem Hintergrund folgen |
| Arbeitsbereichsbild | Ein PNG, JPEG oder GIF hinter den Fenstern, mit `Bildanpassung`, `Bilddeckkraft` und `Bild abdunkeln` |
| Startklang | Dein eigener Klang von 30 Sekunden oder weniger, oder der von LYNX SHARE (`Standardklang`) |

## Dateien

`Optionen › Dateieinstellungen (Suchordner)...`

| Einstellung | Was sie tut |
|---|---|
| Suchordner für fehlende Samples | Das Fenster Fehlende Dateien sucht von selbst in diesen Ordnern und ihren Unterordnern |
| Browser-Ordner | Werden in der Ordnerliste des Browsers gezeigt und ebenfalls nach fehlenden Samples durchsucht |
| Plugin-Ordner | Werden von `Optionen › Nach Plugins suchen` nach Plugins durchsucht |

## LYNX extras

`Optionen › LYNX-Extras...`. Die eigenen Zusätze von LYNX SHARE an einem Ort. Einige, die nur das Aussehen ändern, sind standardmäßig an, ebenso ein paar kleine Ergänzungen: auf die Playlist gezogene MIDI-Dateien werden zu Pattern-Clips, der Gain-Griff eines Clips bleibt im Blick, neue Projekte im Clip-Launch-Layout bekommen für jede Spur eine Mixerspur, die Liste „Zuletzt verwendet“ und eine Zeile pro Plugin in den Plugin-Listen sowie die MIDI-Vorschau, die Tab-Vervollständigung und Neueste Downloads im Browser, und im Clip-Launch-Layout folgt abgelegtes Audio dem Tempo. Zwei der eingeschalteten ändern den Klang: Gedehnte Pattern-Clips wiederholen ihr Pattern, und im Simple-Layout übernimmt ein abgelegter Loop Tempo und Tonart aus seinem Audio. Die übrigen sind aus. **FL-exact** schaltet alle Extras aus bis auf zwei, die auch FL Studio hat: Esc schließt das fokussierte Fenster, und der Startbildschirm. **Recommended** setzt jedes auf seinen Standard zurück. Jeder Schalter ist dieselbe Einstellung wie im Menü oder auf der Seite, die seine Zeile nennt, und die Zeile jedes standardmäßig eingeschalteten sagt es.

| Einstellung | Was sie tut |
|---|---|
| `Lautheitsanzeige neben dem Master (LYNX)` | Short-Term- und Integrated-Lautheit (LUFS) und True Peak des Masters, mit einem Reset-Button |
| `Nur benutzte Inserts anzeigen` | Blendet die Mixer-Inserts aus, die nichts nutzt |
| `Verbindungen zu gelöschten Inserts grau behalten (LYNX)` | Beim Löschen eines Inserts bleiben die Verbindungen, die in ihn gingen, erhalten, sodass sie wieder verbunden werden können |
| `Mixer-Gruppen folgen der Playlist (LYNX)` | Die Gruppen des Mixers spiegeln die Spurgruppen der Playlist |
| `Automationsspuren` | Automation kann in Spuren unter einer Playlist-Spur liegen |
| `Lineal: Song-Takte (LYNX)` | Das Lineal des Piano Roll zeigt die Taktnummern der Stelle im Song, an der das Pattern spielt |
| `Den Wert eines Reglers beim Überfahren neben der Maus anzeigen (LYNX)` | Der Wert erscheint neben dem Mauszeiger, nicht nur in der Hinweisleiste |
| `Nach der Loop-Aufnahme nur den letzten Durchgang abspielen` | Die früheren Durchgänge bleiben darunter, stummgeschaltet |
| `W blendet das Fenster des ausgewählten Geräts ein oder aus` | Eine Taste für die Device View |
| `Ein ausgewähltes Gerät wählt seinen Insert im Mixer aus` | Der Mixer folgt dem Gerät, das in der Device View gewählt ist |
| `Gamecontroller verwenden` | Derselbe Schalter wie auf der MIDI-Seite |
| `Spurkopf ziehen verschiebt die Spur (LYNX)` | An. Einfaches Ziehen am Kopf einer Playlist-Spur verschiebt die Spur. Aus: Das tut nur `Alt`+Ziehen, wie in FL Studio |
| `Ctrl+V pastes files copied in the file manager (LYNX)` | An. Audio- oder MIDI-Dateien, die du in deinem Dateimanager kopiert hast, werden so eingefügt, wie ein Ablegen sie platzieren würde: in der Playlist, im Channel Rack oder im Browser |
| `Einen Effekt-Slot auf einen anderen Insert ziehen, um ihn zu kopieren (LYNX)` | An. Der Name eines Slots, aus dem Effektbereich auf einen Streifen gezogen, kopiert den Effekt mit seinen Einstellungen |
| `Speichern unter und In neuem Projektordner speichern nutzen das Speichern-unter-Fenster (LYNX)` | Aus. Speichern unter nutzt bei einem schon gespeicherten Projekt das Speichern-unter-Fenster statt des Dateidialogs |
| `Shift+drag a selected channel's volume or pan knob: every selected channel follows (LYNX)` | An. Sind im Channel Rack mehrere Kanäle gewählt, bewegt sich der Regler auf jedem von ihnen |
| `Regler und Stummschalter eines ausgewählten Kanals ändern alle ausgewählten Kanäle (LYNX)` | Aus. Dasselbe ohne `Shift`, auch für ein Zurücksetzen und den Stummschalter, wie im Mixer von Ableton Live |
| `Neueste Downloads im Browser (LYNX)` | An. Der Browser listet die Audiodateien, die in deinem Downloads-Ordner ankommen, jede mit einer Schaltfläche `Analysieren`, und ein Hinweis bietet an, eine neue zu analysieren. Siehe [Browser](/wiki/browser/#recent-downloads) |
| `Im Clip-launch-Layout gezogenes Audio folgt dem Tempo` | An. Im Clip-Launch-Layout abgelegtes Audio wird auf das Projekttempo gewarpt (Auto-warp), im selben Undo-Schritt wie das Ablegen |
| `Auf die Playlist gezogenes Audio folgt dem Tempo (Pattern-Layout, LYNX)` | Aus. Dasselbe im Pattern-Layout, wo FL Studio einen abgelegten Clip so lässt, wie er ist |

## Projekt

![Die Projekt-Seite: Zeiteinstellungen, Groove und Stimmung, Zeitbasis und Playlist-Optionen](/assets/img/wiki/settings-project.webp)

`Optionen › Projekteinstellungen (Tempo, Taktart)...`

| Einstellung | Was sie tut |
|---|---|
| `Zeiteinstellungen` | Zeitteilung (Schläge pro Takt, Steps pro Schlag) oder eine klassische Taktart (Zähler und Nenner) |
| `Tempo`, `Schläge pro Takt` | Das Tempo des Projekts und die Schläge in einem Takt |
| `Swing`, `Master-Tonhöhe` | Der globale Swing-Anteil und die Master-Tonhöhe in Cent |
| `Automatische Crossfades` | Sich überlappende Audioclips auf einer Spur blenden über die Überlappung über |
| `Standard-Fade`, `Standard-Crossfade` | Unter `Clip-Fades und Crossfades`: Länge und Form der Fades, die LYNX SHARE hinzufügt (5 ms, S-Kurve oder gerade), und seiner Crossfades (10 ms, S-Kurve oder gleiche Leistung). Das sind deine Einstellungen, nicht die des Projekts |
| `Importierte und abgelegte Audio-Clips erhalten ein Ein- und Ausblenden (LYNX)`, `Aufgenommene Audio-Clips erhalten ein Ein- und Ausblenden (LYNX)`, `Ein Schnitt gibt beiden Teilen an der Schnittstelle ein Fade (LYNX)` | Standardmäßig aus, da FL Studio keinen davon hat. Sie stehen auch unter LYNX extras |
| `Crossfade an einem Schnitt` | Kein Crossfade, oder einer links vom Schnitt, rechts davon oder mittig darauf |
| `Wie in FL (keine Fades)` | Schaltet jeden Schalter aus und setzt Längen und Formen zurück |
| `Comp-Überblendung` | Die Länge der Überblendung beim Comping von Takes, in Millisekunden |
| `Abgeschnittene Noten in Clips spielen` | Eine Note, die vor einem Pattern-Clip beginnt, spielt ab dem Clipanfang |
| `Schnelles Declick für Cut-Gruppen` | Schnelleres Ausblenden, wenn Cut-Gruppen Noten abschneiden |
| `Panorama-Gesetz` | Circular (Mitte bei 0 dB, +3 dB auf der Seite, zu der gepant wird) oder Triangular (die lautere Seite behält ihren Pegel). Für Mixer-Inserts und Sampler-Kanäle |

## Anpassen

Das Fenster `Anpassen` ist keine Seite der Einstellungen. Klicke mit rechts auf die Werkzeugleiste und wähle `Werkzeugleiste anpassen...`, oder klicke mit rechts auf den Kopf einer Playlist-Spur und wähle `Elemente des Spurkopfs...`.

| Tab | Was er tut |
|---|---|
| `Werkzeugleiste` | Welche Bereiche der Werkzeugleiste angezeigt werden, ihre Reihenfolge und Breiten, und deine eigenen Presets der Werkzeugleiste |
| `Angeheftete Aktionen` | Die Befehle, die du aus der Befehlspalette an die Werkzeugleiste angeheftet hast |
| `Spurkopf` | Die Bedienelemente, die die verknüpften Spurköpfe der Playlist zeigen, und die Lautstärke als Fader oder als Regler |
| `Menüs` | Wähle ein Hauptmenü oder ein Rechtsklick-Menü, dann blende seine Einträge aus, verschiebe oder färbe sie und füge Trennlinien hinzu. `Dieses Menü zurücksetzen` und `Alle Menüs zurücksetzen` stellen den Ausgangszustand wieder her. Ein ausgeblendeter Eintrag funktioniert weiter über die Befehlspalette und sein Tastenkürzel |

## Info

`Optionen › Projektinfo...`. Titel, Autor, Genre, Weblink und Kommentare des Projekts sowie `Diese Seite beim Öffnen des Projekts anzeigen`. Unten stehen der Zeitpunkt der Erstellung des Projekts und die Arbeitszeit.

## Wo LYNX Caches ablegt

LYNX SHARE legt einige Arbeitsergebnisse auf der Festplatte ab, damit das nächste Abspielen oder Öffnen schneller geht. Diese Dateien kannst du jederzeit löschen. Sie werden bei Bedarf neu erzeugt, und kein Projekt hängt von ihnen ab, bis auf einen Fall weiter unten.

| Was | Wo | Größe |
|---|---|---|
| Gedehnte Kopien von Samples (entstehen, wenn du Tempo oder Tonhöhe änderst) | Ein Ordner namens `LYNX-cache` im temporären Ordner des Systems | Wird auf 3/4 von 1 GB gekürzt, wenn er über 1 GB liegt, die ältesten zuerst |
| Dekodierte Kopien von Samples, die kein WAV sind, für schnelles Abspielen | Derselbe Ordner `LYNX-cache` | Wird auf 3/4 von 2 GB gekürzt, wenn er über 2 GB liegt, die ältesten zuerst |
| Wellenform-Bilder (`wavecache`) | Cache-Ordner von LYNX SHARE (unten) | Höchstens 600 Dateien; die ältesten gehen zuerst |
| Plugin-Bilder für die Plugin-Liste (`plugin-thumbs`) | Cache-Ordner von LYNX SHARE | Klein |
| Aus einem Video geholter Ton, nach WAV dekodiertes M4A / AAC und ADR-Pieptöne (`video-audio`, `adr`) | Cache-Ordner von LYNX SHARE | Keine Grenze |

Der Cache-Ordner von LYNX SHARE ist `~/.cache/LYNX` unter Linux (oder unter `$XDG_CACHE_HOME`), `~/Library/Caches/LYNX` unter macOS und der Einstellungsordner `LYNX` unter Windows (`%APPDATA%\LYNX`).

Das Kürzen läuft einmal pro Sitzung im Hintergrund. Übrig gebliebene temporäre Dateien im Stretch-Cache, die älter als eine Stunde sind, werden ebenfalls entfernt.

Achtung bei einem Fall: Wenn du den Ton eines Videos an die Playlist schickst, zeigt das Projekt auf die extrahierte WAV-Datei in `video-audio`. Leere diesen Ordner nicht, solange ein Projekt ihn nutzt. `Datei › Alles sammeln und speichern` kopiert solche Dateien ins Projekt.

## Ein Projekt aufräumen

Diese Befehle entfernen Dateien eines Projekts, und sie fragen vorher nach:

| Befehl | Was er tut |
|---|---|
| `Datei › Unbenutzte Aufnahmen löschen und speichern...` | Löscht die Takes dieses Projekts in seinem Ordner `Audio/Recorded`, die kein Kanal und kein Clip nutzt, und speichert dann. Sie wandern in den Papierkorb, wenn das System einen hat. Speichere das Projekt vorher. Wenn du ein Projekt schließt, das Takes hat, die es nicht nutzt, fragt LYNX SHARE dasselbe |
| `Tools › Makros › Unbenutzte Audio-Clips entfernen` | Entfernt die Audioclips, die auf keiner Playlist-Spur liegen |
| `Datei › Alles sammeln und speichern` | Kopiert die Dateien von außerhalb des Projektordners hinein und speichert |

Sicherungen und Autosaves liegen im Ordner `autosave` des Einstellungsordners. LYNX SHARE rotiert sie von selbst.

Wird ein Speichern unterbrochen, kann neben dem Projekt eine versteckte Datei namens `.<project>_temp<letters>.lynx` übrig bleiben. Sie ist eine unvollständige Kopie. Öffnet sich das Projekt selbst ohne Probleme, kannst du sie löschen.

## Gut zu wissen

- Die Zeitbasis ist fest auf 960 Ticks pro Viertelnote. Projekte aus FL Studio werden darauf umgerechnet.
- Taktartwechsel im Verlauf des Songs stehen nicht auf der Projekt-Seite. Füge einen Taktart-Marker auf dem Lineal der Playlist hinzu.
- `Plugins in einem separaten Prozess ausführen` gilt für Plugins, die ab dann geöffnet werden. Öffne das Projekt neu, um die anderen umzuziehen.
- Die Update-Einstellungen fehlen in der Version aus dem Microsoft Store, weil der Store sie aktualisiert.
- Tastenkürzel stehen unter `Optionen › Tastenkürzel verwalten...`, nicht auf einer Einstellungsseite.
- Manche Schalter sind in Menüs, nicht in diesem Fenster. `Niedrige Latenz bei der Aufnahme` steht im Aufnahme-Optionsmenü neben dem Aufnahme-Button und im Menü `Aufnahme auf Festplatte` des Mixers. `Klaviatur-Stil` steht im Menü View des Piano Roll.
- Die Plugin-Datenbank ist ein Ordner, `Plugin-Datenbank` im Ordner `LYNX` deiner Dokumente. Du kannst sie im Dateimanager ordnen.

## Siehe auch

- [Audio einrichten](/wiki/audio-setup/)
- [MIDI-Controller](/wiki/midi-controllers/)
- [Tastenkürzel](/wiki/shortcuts/)
- [Plugins](/wiki/plugins/)
- [Layouts](/wiki/layouts/)
