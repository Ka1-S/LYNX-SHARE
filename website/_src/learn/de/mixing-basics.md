---
source: b00f9c203e
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
## Der Mixer

![Der Mixer mit einem Kanalzug pro Spur](/assets/img/learn/mixing-basics-1.webp)

1. Öffne den Mixer mit `F9`. Jede Spur hat einen Kanalzug: Name, Pan, Fader, Stumm, Solo und Pegelanzeige.
2. Der Master-Kanalzug links ist das, was du hörst und was ein Export schreibt.

## Pegel und Pan

![Ein heruntergezogener Fader](/assets/img/learn/mixing-basics-2.webp)

1. Ziehe an einem Fader, um den Pegel der Spur einzustellen. Stelle zuerst die Pegel ein, vor jedem Effekt.
2. Der Regler über dem Fader schiebt die Spur nach links oder rechts.

Wenn du einen Klang panst, ändert sich auch sein Pegel ein wenig. In LYNX SHARE spielt eine Spur, die in die Mitte gepant ist, wie in FL Studio mit ihrem normalen Pegel (0 dB). Je weiter du den Regler drehst, desto lauter wird die Seite, zu der du drehst, bis zu 3 dB lauter ganz am Rand, während die andere Seite bis auf nichts ausblendet. Ein Klang, der hart nach links oder rechts gepant ist, ist also eine Spur lauter als derselbe Klang in der Mitte. Behalte das im Kopf, wenn du Pegel einstellst, und prüfe die Balance noch einmal, nachdem du etwas weit nach außen gepant hast.

Das ist das `Kreisförmig`-Panning-Gesetz von FL Studio. Projekte können stattdessen das Gesetz `Dreieckig` nutzen, bei dem die lautere Seite nie angehoben wird. Die Wahl steht unter `Optionen › Projekteinstellungen (Tempo, Taktart)...`, bei `Panorama-Gesetz`. Ein Projekt aus FL Studio bringt seine eigene Einstellung mit.

## Stumm, Solo und die Pegelanzeige

![Solo auf einer Spur](/assets/img/learn/mixing-basics-3.webp)

1. Der grüne Schalter schaltet eine Spur stumm; klicke noch einmal, um sie zurückzuholen.
2. `S` schaltet die Spur solo: Du hörst nur sie. Klicke noch einmal, um wieder alles zu hören.
3. Behalte die Pegelanzeige des Masters im Blick: Halte die lautesten Spitzen aus dem roten Bereich.

## Headroom

1. Innerhalb von LYNX SHARE kann eine Spur oder der Master ohne Schaden über 0 dB gehen: Der Mix wird mit weit mehr Spielraum berechnet, als eine Datei hat.
2. Was LYNX SHARE verlässt, hat eine Obergrenze. Die Soundkarte sowie 16-Bit- oder 24-Bit-, MP3-, OGG- und M4A-Exporte schneiden jedes Sample über Vollaussteuerung auf Vollaussteuerung ab. Auf dem Master gibt es keinen Soft-Clipper, daher klingen laute Übersteuerungen hart. Ein 32-Bit-Float-WAV behält sie.
3. Lass ein paar dB Headroom: Zieh lieber die Fader herunter, als den Master hochzudrehen, oder setze einen Limiter ans Ende des Masters.

Siehe auch [Mixer](/wiki/mixer/).
