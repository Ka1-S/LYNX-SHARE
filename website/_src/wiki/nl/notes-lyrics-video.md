---
source: 34e958171d
review: machine-translated, native review due in 0.1.36 (round 190zc-D); export with video, sections, converter: machine-translated in round 193c, native review due in 0.1.36
---
LYNX SHARE bewaart tekst en beeld bij het nummer: je notities, de songtekst en een video om op te werken. Alles wordt in het project opgeslagen.

## Notities

Open het notitievenster via het menu `Beeld`. Het vak bovenaan kiest waar de notities bij horen: `Dit project`, de geselecteerde Playlist-track, de geselecteerde Mixer-insert, de laatste marker op of vóór de afspeelkop, of de geselecteerde Playlist-clip. De tekst volgt de selectie, dus elke track, insert, marker en clip heeft eigen notities.

- `Vastzetten` zet het venster naast de Playlist, en `Losmaken` opent het weer in een eigen venster.
- De projectnotities zijn dezelfde tekst als het songtekstpaneel en de projectopmerkingen. In een `.flp` zijn het de opmerkingen van FL Studio.

## Songtekst

`Beeld › Songtekst` opent een paneel voor de songtekst, met secties en een woordtelling. In de Simple-indeling opent de knop `Songtekst` in de titelbalk van de tijdlijn het. Laat het open tijdens het opnemen, dan heb je de tekst voor je.

## Video

1. Kies `Bestand › Importeren › Videobestand...`. De video komt op een videotrack in de Playlist.
2. Klik met rechts op de kop van de videotrack en kies `Videovenster openen`, of kies `Videovenster` in het menu `Beeld`. Het beeld speelt in de maat met het nummer en volgt de afspeelpositie als je die versleept.
3. Klik met rechts op de videoclip voor `Geluid naar een audioclip extraheren`, of sleep aan de randen om hem in te korten. `Alt` tijdens het slepen gaat buiten het framegrid.

Onder het beeld staan een frame terug, afspelen / stoppen en een frame vooruit, de timecode en het nummer van het frame. De pijltjestoetsen links en rechts gaan een frame verder zolang het videovenster de focus heeft, en de spatiebalk speelt af zoals in het hoofdvenster. Het nummer telt de frames vanaf het begin van het nummer op de framesnelheid van het project, ook waar drop-frame-timecode nummers overslaat.

Klik met rechts in het videovenster voor `Beeldverhouding behouden`, `Altijd bovenop`, `Volledig scherm` en `Ingebrande timecode`. Het venster komt terug op zijn formaat en plek als je het project weer opent.

Importeren gebruikt de decoders van het systeem op Windows en macOS, en heeft FFmpeg nodig op Linux. Om de video opnieuw met je mix te schrijven, vink je `Video (MP4)` onder `Ook opslaan` aan in het exportvenster. Dat heeft op elk systeem FFmpeg nodig. Zie [Exporteren](/wiki/exporting/) en [Probleemoplossing](/wiki/troubleshooting/).

## Zie ook

- [Lay-outs](/wiki/layouts/)
- [Bestandsformaten](/wiki/file-formats/)
- [Komend van BandLab, FL Studio Mobile of GarageBand](/wiki/coming-from-bandlab/)
