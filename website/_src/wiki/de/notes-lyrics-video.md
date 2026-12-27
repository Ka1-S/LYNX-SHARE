---
source: 34e958171d
review: machine-translated, native review due in 0.1.36 (round 190zc-D); export with video, sections, converter: machine-translated in round 193c, native review due in 0.1.36
---
LYNX SHARE speichert Text und Bild mit dem Song: deine Notizen, den Songtext und ein Video, zu dem du arbeitest. Alles wird im Projekt gespeichert.

## Notizen

Öffne das Notizfenster über das Menü `Ansicht`. Das Feld oben wählt, wozu die Notizen gehören: `Dieses Projekt`, die ausgewählte Playlist-Spur, der ausgewählte Mixer-Insert, der letzte Marker an oder vor der Abspielmarke oder der ausgewählte Playlist-Clip. Der Text folgt der Auswahl, sodass jede Spur, jeder Insert, jeder Marker und jeder Clip eigene Notizen behält.

- `Andocken` setzt das Fenster neben die Playlist, und `Abdocken` öffnet es wieder in einem eigenen Fenster.
- Die Projektnotizen sind derselbe Text wie das Songtext-Panel und die Projektkommentare. In einer `.flp` sind sie die Kommentare von FL Studio.

## Songtext

`Ansicht › Text` öffnet ein Panel für den Songtext, mit Abschnitten und einer Wortzahl. Im Simple-Layout öffnet es die Schaltfläche `Text` in der Titelleiste der Zeitleiste. Lass es beim Aufnehmen offen, dann hast du den Text vor Augen.

## Video

1. Wähle `Datei › Importieren › Videodatei...`. Das Video kommt auf eine Videospur in der Playlist.
2. Klicke mit rechts auf den Kopf der Videospur und wähle `Videofenster öffnen`, oder wähle `Videofenster` im Menü `Ansicht`. Das Bild läuft im Takt mit dem Song und folgt der Abspielposition, wenn du sie ziehst.
3. Klicke mit rechts auf den Video-Clip für `Ton in einen Audioclip extrahieren`, oder ziehe an seinen Rändern, um ihn zu kürzen. `Alt` beim Ziehen löst ihn vom Bildraster.

Unter dem Bild stehen ein Bild zurück, Wiedergabe / Stopp und ein Bild vor, der Timecode und die Nummer des Bildes. Die Pfeiltasten links und rechts gehen ein Bild weiter, solange das Videofenster den Fokus hat, und die Leertaste spielt ab wie im Hauptfenster. Die Nummer zählt die Bilder ab dem Anfang des Songs in der Bildrate des Projekts, auch dort, wo Drop-Frame-Timecode Nummern auslässt.

Ein Rechtsklick ins Videofenster bietet `Seitenverhältnis beibehalten`, `Immer im Vordergrund`, `Vollbild` und `Timecode einblenden`. Das Fenster kommt in seiner Größe und an seinem Platz wieder, wenn du das Projekt erneut öffnest.

Der Import nutzt unter Windows und macOS die Decoder des Systems und braucht unter Linux FFmpeg. Um das Video mit deinem Mix neu zu schreiben, kreuze im Exportfenster `Video (MP4)` unter `Auch speichern` an. Das braucht auf jedem System FFmpeg. Siehe [Export](/wiki/exporting/) und [Fehlerbehebung](/wiki/troubleshooting/).

## Siehe auch

- [Layouts](/wiki/layouts/)
- [Dateiformate](/wiki/file-formats/)
- [Umstieg von BandLab, FL Studio Mobile oder GarageBand](/wiki/coming-from-bandlab/)
