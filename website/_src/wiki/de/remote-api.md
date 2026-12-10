---
source: 55d17b6da5
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Die Remote API ist eine kleine lokale Schnittstelle für Skripte, Editoren und andere Programme. Damit kann ein Programm auf deinem Computer das geöffnete Projekt lesen, abspielen und stoppen, das Tempo ändern und Patterns, Kanäle, Plugins und die Playlist bearbeiten. Sie ist für Leute gedacht, die eigene Werkzeuge schreiben. Zum Musikmachen brauchst du sie nicht.

Sie ist standardmäßig aus und nicht dasselbe wie die [Controller-Verknüpfungen](/wiki/midi-controllers/), die einen Regler mit einem MIDI-Controller verbinden.

## Einschalten

1. Öffne `Optionen › Allgemeine Einstellungen...`.
2. Hake im Bereich `Fernsteuerung` die Option `Andere Apps auf diesem PC LYNX steuern lassen (Remote-API)` an.
3. Die Zeile darunter lautet `Fernsteuerung aktiv — lokale Clients können dieses Projekt lesen und bearbeiten.`

Entferne den Haken, um sie zu stoppen. Der Listener schließt sich dann, und die Datei, über die Programme ihn finden, wird entfernt. Ein Programm, das LYNX SHARE für dich startet, kann stattdessen `LYNX_CONTROL_ENABLED=1` setzen.

## Was daran sicher ist

- Sie lauscht nur auf `127.0.0.1`, deinem eigenen Computer. Nichts im Netzwerk kann sie erreichen. Siehe [Datenschutz und Offline-Modus](/wiki/privacy-offline/).
- Ein Programm muss beweisen, dass es ein Geheimnis kennt, das LYNX SHARE bei jedem Start des Listeners in eine private Datei im Einstellungsordner schreibt (`control/connection.json`). Nur dein eigener Benutzer kann diese Datei lesen. Behandle sie wie ein Passwort: Füge sie nie in einen Chat oder Prompt ein.
- Ein Programm, das das Projekt bearbeitet, muss angeben, welches Projekt und welche Revision es gelesen hat. Hast du inzwischen etwas geändert, wird die Bearbeitung mit dem Code `changed` abgelehnt, und nichts wird geschrieben.
- Änderungen werden abgelehnt, während du aufnimmst oder die Maus auf einem Regler gedrückt hältst. Die meisten Bearbeitungen von Patterns, Kanälen, Plugins und der Playlist brauchen außerdem gestoppte Wiedergabe.
- Jede akzeptierte Bearbeitung ist ein Schritt im [Undo-Verlauf](/wiki/undo-history/), du kannst sie also rückgängig machen.

## Für Entwickler

Die vollständige Beschreibung steht in [docs/REMOTE_CONTROL.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/docs/REMOTE_CONTROL.md): der Handshake, jede Operation, die Grenzen und die Fehlercodes. `examples/remote_control.py` im Quelltext ist ein Client, der nur die Python-Standardbibliothek nutzt. Standardmäßig liest er nur den Status.

## Siehe auch

- [MIDI-Controller](/wiki/midi-controllers/)
- [Einstellungen](/wiki/settings/)
- [Kommandozeile](/wiki/command-line/)
