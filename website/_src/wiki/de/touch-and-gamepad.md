---
source: cf4365cd92
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Zwei Extras von LYNX SHARE machen die App ohne Maus und Tastatur spielbar. Beide sind aus, bis du sie einschaltest, und beide kannst du ohne Nachteil ignorieren.

## Touchscreen

Der Touch-Modus ist für Laptops und Tablets mit Touchscreen gemacht. Eine Maus funktioniert weiter wie bisher.

1. Sieht LYNX SHARE zum ersten Mal einen Finger, bietet es `Touch-Modus einschalten` an. Du kannst auch `Ansicht › Touch-Modus` im Simple-Layout nutzen oder den Schalter unter `Optionen › LYNX-Extras...`.
2. Benutze deine Finger.

| Geste | Was sie tut |
|---|---|
| Tippen | Ein Klick |
| Ziehen | Ein Ziehen mit der Maus. Der Finger darf sich bis zu etwa 10 Pixel bewegen und zählt trotzdem als Tippen |
| Langes Drücken (etwa eine halbe Sekunde) | Ein Rechtsklick an dieser Stelle: das Menü dessen, was unter deinem Finger liegt. Funktioniert in jedem Layout |
| Langes Drücken auf einen Regler | Öffnet ein Wert-Popup mit den Buttons `-` und `+` |
| Zwei Finger, die sich gemeinsam bewegen | Scrollt die Timeline und den Editor |
| Zusammenziehen und Spreizen | Zoomt die Timeline und den Editor |

Im [Simple-Layout](/wiki/simple-layout/) macht der Touch-Modus die Bedienelemente außerdem fingergroß (dasselbe wie `Große Bedienelemente (Touch-Größe)` im Menü `Ansicht`). Das Scrollen mit zwei Fingern und das Zoomen per Spreizen funktionieren nur im Simple-Layout. In den anderen Layouts hast du Tippen, Ziehen und langes Drücken.

Zum Spielen von Noten mit dem Finger siehe die Touch-Klaviatur unter [MIDI-Controller](/wiki/midi-controllers/).

## Gamecontroller

Ein Gamecontroller steuert den Transport und lässt sich mit jedem Bedienelement verknüpfen. Er funktioniert unter Windows und Linux mit Controllern im Xbox-Stil. Unter macOS erscheint beim Ankreuzen `Gamecontroller werden auf diesem System noch nicht unterstützt. Stattdessen einen MIDI-Controller verwenden.`

1. Schließe den Controller an.
2. Öffne `Optionen › MIDI-Einstellungen...` (`F10`) und hake `Gamecontroller verwenden` an.
3. LYNX SHARE zeigt `Gamecontroller verbunden`. Es zeigt `Gamecontroller getrennt`, wenn du ihn abziehst.

### Die Standardbelegung

| Bedienelement | Was es tut |
|---|---|
| `A` | Wiedergabe / Stopp |
| `B` | Aufnahme |
| `X` | Rückgängig |
| `Y` | Metronom |
| Steuerkreuz oben / unten | Vorherige Spur / nächste Spur |
| Steuerkreuz links / rechts | Einen Takt zurück / einen Takt vor |
| `LB` / `RB` | Vorheriges Pattern / nächstes Pattern |
| `Start` | Das Export-Fenster |
| `Zurück` (gehalten) | Zeigt ein Bild der ganzen Belegung |
| `LT` / `RT` | Lautstärke der gewählten Spur runter / hoch, solange gehalten, 12 dB pro Sekunde bei vollem Druck |
| Linker Stick, links und rechts | Das Pan der gewählten Spur |
| Rechter Stick | Frei: Verknüpfe ihn mit einem beliebigen Regler |

### Einen Button oder Stick mit einem Bedienelement verknüpfen

Jeder Button und jeder Stick sendet außerdem einen MIDI-Controller auf Kanal 16. Buttons senden 127 beim Drücken und 0 beim Loslassen. Die Sticks und Trigger senden 0 bis 127, wobei die Sticks in der Mitte bei 64 stehen.

1. Klicke mit rechts auf einen Regler und wähle `Schnellverknüpfung: einen Regler am Controller bewegen (LYNX)`.
2. Bewege den Stick oder drücke den Button am Controller.

Die Verknüpfung funktioniert wie jede andere [MIDI-Controller-Verknüpfung](/wiki/midi-controllers/). Die verwendeten Controller sind 102 bis 115 für die 14 Buttons, 20 und 21 für die Trigger und 116 bis 119 für die Stick-Achsen.

## Siehe auch

- [Simple-Layout](/wiki/simple-layout/)
- [MIDI-Controller](/wiki/midi-controllers/)
- [Einstellungen](/wiki/settings/)
