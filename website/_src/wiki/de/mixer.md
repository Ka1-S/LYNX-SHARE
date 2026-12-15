---
source: 98b33eb98a
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![Der Mixer](/assets/img/mixer.webp)

Jeder Kanal spielt über ein Mixer-Insert (eine Mixer-Spur, auch Insert genannt). Playlist-Spuren sind keine Mixer-Spuren: Sie enthalten nur Clips, und ein Clip spielt über die Inserts seiner Kanäle, egal wo er liegt, deshalb ist Playlist-Spur 1 nicht Insert 1. Jedes Insert hat einen Fader, Pan, Stumm und Solo, eine Spitzenpegelanzeige, bis zu 25 Effekt-Slots mit je einem Dry/Wet-Anteil und einen eingebauten EQ. Alle Inserts enden im Master, solange du sie nicht anders routest. Mit `F9` zeigst du den Mixer an oder blendest ihn aus.

Ein Projekt kann bis zu 500 Inserts haben. Der Mixer hat eine Leiste zum Hinzufügen eines neuen. Das Feld in der Titelleiste des Mixers wählt eines von acht Streifenlayouts, von `Kompakt` bis `Extra groß`.

## Einen Effekt auf einen Kanal legen

1. Wähle im [Channel Rack](/wiki/channel-rack/) den Kanal aus und drücke `Ctrl+L`. Der Kanal geht an ein freies Insert, das seinen Namen und seine Farbe übernimmt.
2. Drücke `F9`, um den Mixer anzuzeigen, und klicke auf den Streifen dieses Inserts.
3. Klicke im Effektbereich auf einen leeren Slot und wähle einen Effekt.
4. Klicke auf den Namen des Slots, um das Fenster des Effekts zu zeigen oder auszublenden.
5. Klicke auf das Lämpchen des Slots, um den Effekt zu umgehen und zu vergleichen.

## Einen Kanal an ein Insert senden

Ziehe im Channel Rack das Routing-Feld des Kanals (oder nutze das Mausrad darauf), um die Insert-Nummer zu wählen. Ein Doppelklick auf das Feld zeigt dieses Insert im Mixer.

`Ctrl+L` im Channel Rack wirkt auf mehrere gewählte Kanäle gleichzeitig. Jeder geht an sein eigenes freies Insert.

Hat der Mixer den Fokus, schickt `Ctrl+L` (`Ausgewählte Kanäle auf diese Spur routen`) die gewählten Kanäle auf das gewählte Insert, und `Ctrl+Shift+L` (`Ausgewählte Kanäle ab dieser Spur routen`) schickt sie auf aufeinanderfolgende Inserts ab diesem.

Um Playlist-Spuren mit Inserts zu paaren, verknüpft `Playlist-Spuren mit Mixer-Inserts verknüpfen` im Playlist-Menü Spur 1 mit Insert 1, Spur 2 mit Insert 2 und so weiter, für das aktuelle Projekt. Zeigst du auf den Kopf einer Playlist-Spur, siehst du, wo ihre Clips zu hören sind (`Routing-Hinweise (LYNX)` unter Settings › LYNX extras).

## Inserts auswählen und verschieben

- Klicke auf einen Streifen, um ihn zu wählen.
- `Ctrl`+Klick oder Ziehen über mehrere Streifen wählt einen Bereich. `Ctrl+Shift`+Klick fügt einen hinzu oder nimmt ihn heraus.
- Ziehe einen Streifen zur Seite oder drücke `Alt+Left` und `Alt+Right`, um die gewählten Inserts zu verschieben.
- Klicke mit rechts auf einen Streifen für das Insert-Menü. `F2` benennt das gewählte Insert um und färbt es.
- `Del` oder `Delete` im Insert-Menü löscht die gewählten Inserts. LYNX SHARE fragt vorher nach. Hake `Meine Auswahl merken` an, um die Frage beim nächsten Mal zu überspringen.

Beim Verschieben, Einfügen oder Löschen von Inserts bleiben Sends, Sidechains und Automation bei ihrem Insert.

Der Abschnitt `Mixer` im Insert-Menü und `Optionen › Mixer` haben zwei weitere Befehle. `Inserts wie die Playlist anordnen` schiebt die Inserts, die mit Playlist-Spuren verknüpft sind, in der Reihenfolge der Playlist nach vorn. Ist `Verbindungen zu gelöschten Inserts grau behalten (LYNX)` an, bleiben die Sends, die in ein gelöschtes Insert gingen, ausgegraut erhalten, sodass du sie wieder verbinden kannst.

## Panorama-Gesetz

Der Pan-Regler eines Inserts folgt dem Panning-Gesetz von FL Studio. Das Projekt speichert die Wahl unter `Optionen › Projekteinstellungen (Tempo, Taktart)...`, bei `Panorama-Gesetz`. Neue Projekte starten mit `Kreisförmig`. Ein aus FL Studio importiertes Projekt behält das Gesetz, mit dem es gespeichert wurde.

| Gesetz | Mitte | Zu einer Seite gepant |
|---|---|---|
| `Kreisförmig` | Beide Seiten bei 0 dB | Die Seite, zu der du pant, steigt bis +3 dB am Rand. Die andere fällt und ist am Rand still |
| `Dreieckig` | Beide Seiten bei 0 dB | Die lautere Seite bleibt bei 0 dB, die andere fällt linear bis zur Stille |

Einige Werte für einen Mono-Klang, der nach rechts gepant wird:

| Regler | `Kreisförmig` links / rechts | `Dreieckig` links / rechts |
|---|---|---|
| Mitte | 0 dB / 0 dB | 0 dB / 0 dB |
| 50 % rechts | -5,3 dB / +2,3 dB | -6,0 dB / 0 dB |
| 100 % rechts | still / +3,0 dB | still / 0 dB |

Das Gesetz gilt für die Mixer-Inserts und für die Sampler-Kanäle. Es bestimmt auch das Pan der Kanäle, die Plugins hosten, in Projekten mit FL-Pegeln. Dort bewegt sich das Pan in Schritten von 1/64, wie in FL Studio.

LYNX SHARE hat nur die beiden Gesetze von FL Studio. Es gibt noch keine Liste weiterer Gesetze (-2,5 dB, -4,5 dB, -6 dB) und keinen Pan-Modus pro Spur. Klingt ein Mix an den Seiten lauter, als du erwartet hast, probiere `Dreieckig`.

Eine Einführung ins Pan für Einsteiger findest du unter [Mixing-Grundlagen](/learn/mixing-basics/).

## Stumm und Solo

Klicke auf das Stumm-Lämpchen, um ein Insert stummzuschalten. Mit Rechtsklick oder `Ctrl`+Klick darauf schaltest du es solo. `S` schaltet die gewählten Inserts solo, und `Alt+S` schaltet sie zusammen mit den Inserts solo, die sie speisen.

Ein stummgeschaltetes Insert hält seine Anzeige in Bewegung. In neuen Projekten und in importierten FL-Studio-Projekten lässt es außerdem weiter seine Effekte laufen, und nur sein Ausgang zum Master und seine Sends sind abgeschnitten. Damit ein stummes Insert nicht mehr rechnet, schalte `Stummgeschaltete Inserts verarbeiten nichts (LYNX, spart CPU; dieses Projekt)` im Abschnitt `Mixer` des Insert-Menüs oder unter `Optionen › Mixer` ein. Seine Anzeige steht dann still, und seine Effekte starten frisch, wenn du die Stummschaltung aufhebst.

## Effekte

Der Effektbereich zeigt die Slots des gewählten Inserts, zehn Zeilen auf einmal; die Liste scrollt, wenn das Insert mehr hat. Der Tab `+` unter der Liste fügt einen Slot hinzu, einen pro Klick, bis zu 25.

- Ziehe einen Slot oder nutze das Mausrad darüber, um ihn nach oben oder unten zu verschieben.
- Klicke mit rechts auf einen Slot für seine Optionen (ersetzen, verschieben, löschen).
- `Löschen...` im Menü eines Slots, oder `Del`, solange das Menü offen ist, fragt nach, bevor es das Plugin löscht, wie in FL Studio. Mit angehaktem `Meine Auswahl merken` fragt es nicht mehr, und `Meldungen verwalten` in den General settings bringt die Frage zurück.
- `In Audio-Effekt-Rack gruppieren` im Menü des Slots legt den Effekt in ein neues Rack, und `Alle in Audio-Effekt-Rack gruppieren` tut das für die ganze Kette. `Gruppierung aufheben` legt die Effekte eines Racks mit einer Kette wieder in die Slots.
- Der Schalter in der Kopfzeile des Bereichs schaltet alle Effekte des Inserts ein oder aus. Das tut auch der Stecker in der Symbolreihe unter jedem Streifen, wie in FL Studio; ein Rechtsklick darauf öffnet die Effekt-Editoren des Inserts.
- Du kannst einen Effekt aus der Plugin-Datenbank des [Browsers](/wiki/browser/) auf ein Insert oder einen Effekt-Slot ziehen.
- Um einen Effekt auf ein anderes Insert zu kopieren, ziehe `Preset speichern unter...` aus dem Menü des Slots auf den Streifen dieses Inserts (die Kopie kommt in seinen ersten freien Slot) oder auf einen Slot des Effektbereichs (sie ersetzt, was dort ist). Die Kopie behält die aktuellen Einstellungen des Plugins. Ist `Einen Effekt-Slot auf einen anderen Insert ziehen, um ihn zu kopieren (LYNX)` an, wie standardmäßig, kannst du auch den Namen des Slots aus dem Bereich auf einen Streifen ziehen.
- Um ein ganzes Insert zu kopieren, ziehe `Mixer-Insert-Zustand speichern unter...` aus dem Untermenü `Datei` des Insert-Menüs auf einen anderen Streifen. Dieses Insert bekommt dieselben Effekte, denselben Pegel, Pan, EQ, Namen und dieselbe Farbe und behält sein eigenes Routing.
- `Klare Stimme` im Insert-Menü legt eine fertige Kette zur Gesangsbereinigung auf das Insert.

## Edison in einem Slot

Edison, der Audioeditor und Recorder, kann in jedem Effekt-Slot sitzen, mehrere pro Insert. Sein Fenster ist der Audioeditor mit einer Reihe von Aufnahme-Reglern.

- `Audio-Editor öffnen` (`Ctrl+E`) im Insert-Menü lädt Edison in den ersten leeren Slot des Inserts und öffnet ihn. `Audio-Editor öffnen und aufnehmen` (`Shift+E`) lädt ihn aufnahmebereit, sobald der Song spielt.
- Die Aufnahmemodi sind `Jetzt`, `Bei Eingang` (der Standard: er wartet, bis der Eingang eine Schwelle überschreitet), `Eingang` und `Bei Wiedergabe`. `Anhängen` setzt eine neue Aufnahme hinter das bereits vorhandene Audio. Die maximale Aufnahmezeit ist `Unbegrenzt` oder 1, 3, 5, 10, 30 oder 60 Minuten: Ein neuer Slot startet bei 30, `Audio-Editor öffnen und aufnehmen` setzt 5.
- `Sync` spielt das Audio von Edison zur Songzeit, während der Song spielt.
- Edison nimmt weiter auf, nachdem du sein Fenster geschlossen hast.
- `Tools › Makros › Alle Edison-Instanzen entfernen` leert nach einer Rückfrage jeden Edison-Slot im Projekt.
- Edison-Slots in FL-Studio-Projekten (.flp) öffnen sich mit ihrem Audio.

## Insert-EQ

Jedes Insert hat einen eigenen EQ. Ziehe ein Band, um Frequenz und Pegel einzustellen, nutze das Mausrad für die Breite und klicke doppelt auf ein Band, um es auf 0 dB zurückzusetzen. Klicke mit rechts auf den Titel des EQ, um ihn zu umgehen. Willst du einen Mixer ohne eingebauten EQ, kannst du neue Projekte so einstellen, dass sie mit einem sauberen Mixer starten.

## Routing, Sends und Sidechain

![Der Mixer mit gewähltem Insert Kick, seinen Sends als Kabel unter den Streifen und dem Effektbereich rechts](/assets/img/wiki/mixer-sends.webp)

Wähle das Insert, das du routen willst. Jeder andere Streifen hat dann einen Routing-Schalter:

- Klicke auf den Schalter eines anderen Streifens, um das gewählte Insert dorthin zu senden. Ziehen nach dem Einschalten stellt den Send-Pegel ein.
- `Ctrl`+Klick routet nur an dieses Insert.
- `Shift`+Klick erzeugt einen Sidechain-Send. `Ctrl+Shift`+Klick macht ihn zu einem reinen Sidechain.
- Ein Rechtsklick öffnet dieselben Möglichkeiten als Menü.
- Für einen Pre-Fader-Send klicke mit der rechten Maustaste auf den Routing-Schalter oder den Pegelregler des Sends und hake `Pre-Fader-Send (der Fader dieser Spur ändert ihn nicht)` an. Der Send ist dann mit `PRE` markiert.

Effekte mit Side-Eingang, etwa ein Kompressor, haben eine Auswahl `Sidechain von`, die die Inserts zum Abhören auflistet. Wählst du eines, wird die Route für dich angelegt.

## Gruppen und VCA-Fader

Mixer-Gruppen klappst du mit ihrem Pfeil ein (oder mit `Alt`+Klick alle Gruppen). Ein VCA-Fader bewegt den Pegel seiner Mitglieds-Inserts, die ihre eigenen Fader behalten. Lege einen im Insert-Menü an: Wähle unter Gruppe `VCA › Neuer VCA aus Auswahl`.

## Headroom und Übersteuerungen

Der Mixer rechnet mit 32-Bit-Gleitkomma, daher kann eine Spur oder der Master über 0 dB gehen und später ohne Schaden wieder herunterkommen. Die Obergrenze liegt am Ausgang: Die Soundkarte sowie 16-Bit- oder 24-Bit-WAV-, FLAC-, AIFF-, MP3-, OGG- und M4A-Exporte schneiden jedes Sample über Vollaussteuerung auf genau Vollaussteuerung ab. LYNX SHARE hat keinen versteckten Soft-Clipper auf dem Master, daher klingen Übersteuerungen, die den Ausgang erreichen, hart, und die Master-Anzeige wird rot, wenn sie auftreten. Ein 32-Bit-Float-WAV behält die Übersteuerungen. Um sauber zu bleiben, lass auf dem Master ein paar dB Headroom: Zieh die Spur-Fader herunter oder beende die Kette des Masters mit einem Limiter.

## Aufnahme

Jedes Insert hat einen Button zum Scharfschalten der Aufnahme: den Punkt in der Symbolreihe unter seinem Streifen und den Button neben dem Eingangsfeld des Effektbereichs. Ist ein Insert scharf, nehmen Rec und Wiedergabe seinen Audioeingang in einen Playlist-Clip auf. Ein scharfes Insert ohne Eingang nimmt das Audio auf, das in es geleitet wird, an der Stelle, die im Menü des Eingangsfelds gewählt ist (standardmäßig `Nach dem EQ`), sodass du ein Insert bouncen kannst, während du zuhörst. `Shift+R` schaltet das gewählte Insert scharf und startet die Aufnahme in einem Schritt. Siehe [Aufnahme](/wiki/recording/).

Wählst du für ein Insert einen externen Eingang, das auch anderes Audio aufnimmt, fragt LYNX SHARE, ob es auf `Nur externer Eingang` umgeschaltet werden soll, damit die Aufnahme nur den Eingang enthält. `Mixer › Aufnahme auf Festplatte › Aufnahmen an die Audiolatenz angleichen` im Insert-Menü ist standardmäßig an. Ausgeschaltet, werden aufgenommene Takes ganz ohne Latenzausgleich platziert.

## Tasten

`Ctrl+L` und `Ctrl+Shift+L` haben diese Bedeutung nur, solange der Mixer den Fokus hat.

| Befehl | Taste | Was er tut |
|---|---|---|
| Kanäle verknüpfen | `Ctrl+L` | Verknüpft die gewählten Kanäle mit dem gewählten Insert |
| Mit aufeinanderfolgenden Inserts verknüpfen | `Ctrl+Shift+L` | Verknüpft die gewählten Kanäle mit Inserts ab dem gewählten |
| Inserts verschieben | `Alt+Left` / `Alt+Right` | Verschiebt die gewählten Inserts |
| Umbenennen und färben | `F2` | Benennt das gewählte Insert um und färbt es |
| Solo | `S` | Schaltet die gewählten Inserts solo |
| Solo mit Quellen | `Alt+S` | Schaltet die gewählten Inserts und die Inserts solo, die sie speisen |
| Inserts löschen | `Del` | Löscht die gewählten Inserts, nach einer Nachfrage |
| Scharfschalten und aufnehmen | `Shift+R` | Schaltet das gewählte Insert scharf und startet die Aufnahme |
| Audio-Editor öffnen | `Ctrl+E` | Lädt Edison in den ersten leeren Slot des Inserts und öffnet ihn |
| Audio-Editor öffnen und aufnehmen | `Shift+E` | Dasselbe, aufnahmebereit, sobald der Song spielt |

## Gut zu wissen

- `Lautheitsanzeige neben dem Master (LYNX)` unter `Optionen › Mixer` zeigt die Short-Term- und die Integrated-Lautheit (LUFS) sowie den True Peak des Master-Ausgangs, mit einem Button `Reset`.
- `Fader- und Routing-Automationen ebenfalls ausgleichen (LYNX)` unter `Plugin-Latenzausgleich` im Insert-Menü ist in neuen Projekten an. Es ist eine Einstellung für das ganze Projekt. Bei Plugins mit Latenz spielt es die Automation von Fadern, Panorama, Sends und VCA-Fadern so spät wie das Audio, auf das sie wirkt. FL Studio verzögert nur die Automation von Plugin-Reglern, daher klingt dasselbe Projekt dort etwas anders. Projekte aus FL Studio und ältere Projekte haben es aus, und `Wie FL` ändert es nicht.
- Ein Instrument-Plugin mit mehreren Ausgängen kann jeden Ausgang auf einem eigenen Insert spielen. Siehe [Plugins von Drittanbietern](/wiki/plugins/).
- `Ctrl+L` macht im Channel Rack und im Mixer Unterschiedliches. Im Rack wählt es freie Inserts. Im Mixer nutzt es das gewählte Insert.
- Die Routing-Schalter erscheinen auf den anderen Streifen, nicht auf dem gewählten.
- Das Limit sind 500 Inserts pro Projekt und bis zu 25 Effekt-Slots pro Insert (bei FL Studio sind es standardmäßig 10). `.flp`- und `.flm`-Dateien enthalten FLs 10 Slots, ein `.flp`-Export führt Effekte jenseits von Slot 10 daher als verworfen auf.
- `Anzahl der Effekt-Slots neuer Mixer-Inserts` unter `Optionen › Allgemeine Einstellungen` legt fest, mit wie vielen Slots (1 bis 25, Standard 10) die Inserts beginnen, die du hinzufügst.
- Die Aufnahme von Edison wird als WAV-Datei im Ordner des Projekts gespeichert, nicht in der Projektdatei.
- Der Session-Mixer unter dem Clip-Raster gehört nur zum Clip-Launch-Layout. Er zeigt dieselben Inserts wie dieser Mixer. Siehe [Layouts](/wiki/layouts/).

## Siehe auch

- [Channel Rack](/wiki/channel-rack/)
- [Aufnahme](/wiki/recording/)
- [Automation](/wiki/automation/)
- [Plugins von Drittanbietern](/wiki/plugins/)
- [Instrumente und Effekte](/instruments-and-effects/)
- [Lautheitsanzeigen](/wiki/loudness-meters/)
- [An Outboard-Geräte senden](/wiki/hardware-outputs/)
