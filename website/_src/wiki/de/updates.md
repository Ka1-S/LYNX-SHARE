---
source: f1e2d4304c
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
LYNX SHARE wird oft aktualisiert. Es kann dir sagen, wann eine neue Version erschienen ist, sie installieren und die frühere zurückholen, wenn dir die neue nicht passt. Dafür gibt es kein Konto und keinen LYNX-Server: Die Versionsliste stammt von der öffentlichen Release-Seite des Projekts auf GitHub.

## So funktioniert die Prüfung

Beim ersten Start von LYNX SHARE zeigt die Willkommenskarte `Automatisch nach Updates suchen`, angehakt. Vor deiner Antwort auf die Karte wird nichts abgefragt. Danach liest LYNX SHARE einige Sekunden nach jedem Start die Liste der Releases und vergleicht die neueste Nummer mit seiner eigenen. Die Liste wird drei Stunden lang behalten, sodass die Prüfung in dieser Zeit höchstens einmal nachfragt.

Gibt es eine neuere Version, steht in einer Leiste unter der Werkzeugleiste `LYNX SHARE <version> ist verfügbar`. Sie hat `Neuigkeiten`, einen Button `Aktualisieren` (oder `Herunterladen...`, siehe unten) und einen Schließen-Button, der diese Version überspringt. `Hilfe › Neu in dieser Version...` öffnet die Release Notes auf der Website.

Um die automatische Prüfung auszuschalten, öffne `Optionen › Allgemeine Einstellungen...` und entferne den Haken bei `Automatisch nach Updates suchen` im Bereich `Updates`. `Jetzt suchen` dort und `Hilfe › Nach Updates suchen...` fragen jederzeit nach. Schlägt eine Prüfung fehl, sagt es dir nur eine manuelle Prüfung; die automatische bleibt still.

## Kanäle

Es gibt keinen Kanal zu wählen. LYNX SHARE bietet immer das neueste Release an, das eine höhere Versionsnummer als deine hat, und die Stufe im Namen (`alpha`, `beta`) entscheidet nichts. Ein Build und sein eigenes Release sind dieselbe Version, daher wird 0.1.34 nicht 0.1.34-beta angeboten.

## Was `Aktualisieren` tut

| Dein Build | Was passiert |
|---|---|
| Windows-Installer | Lädt den neuen Installer herunter, bittet dich, dein Projekt zu speichern, installiert ihn und startet neu |
| Windows-Portable-Zip, macOS | Lädt die neue Datei in deinen Downloads-Ordner und zeigt sie |
| Linux-AppImage | Aktualisiert die AppImage-Datei an Ort und Stelle und lädt, wenn möglich, nur das Geänderte herunter |
| Linux `.tar.gz` | `Herunterladen...` öffnet die Release-Seite in deinem Browser |
| Microsoft Store | Der Store aktualisiert es. Dieser Build hat keine Prüfung und keine Update-Leiste |

Jeder Download wird vor der Verwendung mit der `SHA256SUMS.txt` seines Releases abgeglichen. Eine beschädigte Datei wird abgelehnt. Nach einem AppImage-Update bietet die Leiste `Alte Kopie löschen...` an und fragt vorher nach.

## Zur früheren Version zurückgehen

`Hilfe › Zurück zu <version>...` (auch `Optionen › Allgemeine Einstellungen...`, `Updates`) installiert die Version, die du vor dem letzten Update hattest. Kennt LYNX SHARE sie nicht, heißt der Eintrag `Zurück zur vorherigen Version...` und wählt das neueste Release, das älter ist als deines.

1. Wähle den Eintrag. LYNX SHARE sagt, welche Version es installieren wird.
2. Klicke auf `Zurück`. Dein Projekt wird zuerst gespeichert und nach dem Neustart wieder geöffnet.
3. Die ältere Version startet. Die automatische Prüfung bietet die Version, die du verlassen hast, nicht gleich wieder an. `Hilfe › Nach Updates suchen...` tut es weiterhin.

Mit der neueren Version gespeicherte Projekte lassen sich in der älteren weiterhin öffnen. LYNX SHARE sagt dir, wenn ein Projekt aus einer neueren Version stammt. Ist darin etwas dort nicht bekannt, nutze `Datei › Eine Kopie für ein älteres LYNX speichern...`, bevor du zurückgehst (siehe [Speichern, Versionen und Sicherungen](/learn/save-backups/)).

## Offline

Mit `LYNX_OFFLINE=1` oder der Option `--offline` wird nichts geprüft oder heruntergeladen. Siehe [Datenschutz und Offline-Modus](/wiki/privacy-offline/).

## Siehe auch

- [Installieren und aktualisieren](/wiki/install/)
- [Datenschutz und Offline-Modus](/wiki/privacy-offline/)
- [Updates](/updates/)
- [Fehlerbehebung](/wiki/troubleshooting/)
