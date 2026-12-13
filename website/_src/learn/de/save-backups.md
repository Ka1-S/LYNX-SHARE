---
source: 46951eab95
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
## Speichern unter

![Das Projekt gespeichert als My beat](/assets/img/learn/save-backups-1.webp)

1. Wähle `Datei › Speichern unter...` und gib dem Projekt einen Namen. Ein LYNX-Projekt (.lynx) behält die Patterns, den Mixer, die Plugins und ihre Einstellungen und verweist auf seine Samples und Aufnahmen, die eigene Dateien bleiben.
2. Ab jetzt speichert `Datei › Speichern` (`Ctrl+S`) darüber. Die ersetzte Datei kommt in die Sicherungen.

## Neue Version speichern

![Als neue Version gespeichert](/assets/img/learn/save-backups-2.webp)

1. Probierst du eine Idee aus? `Datei › Neue Version speichern` (`Ctrl+N` im Pattern-Layout, wie in FL Studio; `Ctrl+Alt+S` in jedem Layout) speichert das Projekt als My beat_2 neben dem ersten, und du arbeitest darin weiter.
2. LYNX legt außerdem während der Arbeit Sicherungen an, ein Absturz oder ein Fehler kostet also wenig.

## Versionen und Sicherungen

![Das Versionen-Fenster](/assets/img/learn/save-backups-3.webp)

1. `Datei › Versionen...` listet die gespeicherten Versionen und die Sicherungen dieses Projekts auf, die neueste zuerst.
2. Wähle eine aus und klicke auf `Als Kopie öffnen`: Sie öffnet sich als neues, ungespeichertes Projekt, und die Dateien bleiben unverändert. Mit `Label...` fügst du eine Notiz hinzu.
3. `Datei › Zur letzten Sicherung zurückkehren...` ersetzt das offene Projekt durch seine neueste Sicherung. Die Projektdatei selbst ändert sich erst, wenn du speicherst.

## Eine Kopie für ein älteres LYNX speichern

Ein Freund mit einem älteren LYNX SHARE kann ein Projekt aus einer neueren Version nicht immer öffnen, und ein Projekt, das eine neuere Version gespeichert hat, lässt sich nach dem Zurückwechseln vielleicht nicht mehr öffnen. Mach in beiden Fällen eine Kopie für die ältere Version.

1. Öffne das Projekt und wähle `Datei › Eine Kopie für ein älteres LYNX speichern...`.
2. Wähle unter `Für` die Version aus, zum Beispiel `LYNX SHARE 0.1.33`. Das Fenster listet auf, was diese Version nicht behalten kann. Klangänderungen stehen zuerst unter `Kann dort anders klingen:`, danach `Weggelassen (der Klang bleibt):`. Steht dort `Nichts geht verloren`, enthält die Kopie das ganze Projekt.
3. Klicke auf `Kopie speichern...` und wähle, wo sie gespeichert wird.

Das offene Projekt und seine Datei bleiben unverändert. Die Kopie ist eine normale `.lynx`-Datei. Ein Effekt oder Instrument, das die alte Version nicht kennt, wird an seiner Stelle zu einem ausgeschalteten oder schlichten Platzhalter, damit die Slots danach ihre Reihenfolge behalten. Die Liste zeigt diese Fälle.

Das Fenster bietet die Versionen an, die das Projektformat geändert haben: 0.1.33, 0.1.32, 0.1.31, 0.1.30, 0.1.28 und 0.1.27. Versionen, die nicht in der Liste stehen (0.1.29 und alles vor 0.1.27), werden nicht angeboten.

## Ein Projekt auf einen anderen Computer bringen

1. Samples und Aufnahmen sind Dateien neben der `.lynx`, nicht darin. `Datei › Alles sammeln und speichern` kopiert die von außerhalb des Projektordners hinein und speichert; hake `Datei › Immer sammeln und speichern` an, damit das bei jedem Speichern passiert.
2. `Datei › Exportieren › Gezipptes Loop-Paket...` schreibt eine einzige `.zip` mit dem Projekt und jeder Datei, die es benutzt: Kopiere diese Datei auf den anderen Computer.
3. `Datei › Projektordner öffnen` zeigt, wo das Projekt und seine Dateien liegen.

Siehe auch [Rückgängig und Verlauf](/wiki/undo-history/).
