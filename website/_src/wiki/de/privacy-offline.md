---
source: 6efa5a9d61
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
LYNX SHARE hat keine Telemetrie, keine Analytics, keine Werbung, kein Konto und keine Lizenzprüfung. Fast alles bleibt auf deinem Computer. Diese Seite listet die wenigen Fälle auf, in denen es sich verbindet, und wie du sie alle abstellst. Die vollständige Richtlinie ist [PRIVACY.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/PRIVACY.md).

## Wen LYNX SHARE kontaktiert

| Was | Wohin | Wann | So schaltest du es aus |
|---|---|---|---|
| Update-Prüfung | Die öffentliche Release-Liste von GitHub | Einige Sekunden nach dem Start, höchstens alle drei Stunden, und nur, wenn du es auf der Willkommenskarte angelassen hast | `Optionen › Allgemeine Einstellungen...`, entferne den Haken bei `Automatisch nach Updates suchen` |
| Update-Download, `Go back to...` | Die Releases des Projekts auf GitHub | Nur, wenn du klickst | Nicht klicken |
| Absturzbericht | `lynx-share.com` | Nur, wenn du auf `Senden` klickst oder `Immer senden` gewählt hast | `Optionen › Allgemeine Einstellungen...`, `Absturzberichte`, `Nie senden` |
| Stem-Modell | Hugging Face | Einmalig, nur nachdem du `Stems aus Sample extrahieren` gewählt und dem Download zugestimmt hast. Dein Audio wird nicht hochgeladen | Nicht zustimmen |
| Live-Session | `relay.lynx-share.com` | Nur, solange du in einer Live-Session bist. Sie ist Ende-zu-Ende-verschlüsselt, und das Relay kann sie nicht lesen | Die Session verlassen |

Ein Paket (`Projekt senden...`, `Part zusammenführen...`) ist eine Datei und nutzt kein Netzwerk. Die Option `Fernsteuerung` lauscht nur auf deinem eigenen Computer (`127.0.0.1`), und der Plugin-Scan und die Sandbox sind lokal.

Links im Menü `Hilfe`, im Support-Fenster, in `Projektinfo` und der Übersetzungslink öffnen deinen Webbrowser nur, wenn du sie anklickst. Die Verbindung stellt dann der Browser her, nicht LYNX SHARE.

Plugins von Drittanbietern sind andere Programme. Sie können von sich aus Lizenzen prüfen oder Preset-Stores öffnen, auch während sie gescannt werden. LYNX SHARE kann das von innen nicht verhindern.

## Offline arbeiten

Für einen Computer ohne Netzwerk oder die Sandbox eines Paketierers stellst du den Offline-Modus ein. Er bleibt an, was auch immer die Einstellungen sagen.

- Setze die Umgebungsvariable `LYNX_OFFLINE=1` (`true`, `yes` und `an` funktionieren auch), oder
- starte das Programm mit `--offline`, zum Beispiel `LYNX.exe --offline`.

Dann öffnet LYNX SHARE von sich aus keine Netzwerkverbindung:

- die Update-Prüfung läuft nicht, und `Aktualisieren` und `Go back to...` melden, dass das Programm offline ist;
- `Live-Session starten...` und `Live-Session beitreten...` sind mit einem Hinweis ausgegraut;
- ein Absturzbericht wird nie gesendet. Er wartet im Einstellungsordner und geht später raus, wenn der Modus aus ist und du zustimmst;
- das Stem-Modell wird nicht heruntergeladen. Ist es schon installiert, funktioniert es wie gewohnt. Um es offline zu nutzen, kopiere die Datei in den Modelle-Ordner.

`Projekt senden...` und `Part zusammenführen...` funktionieren weiterhin. Der Modus ändert keine Einstellung: Ohne die Variable verhält sich dieselbe Installation wie vorher. In den Einstellungen gibt es keinen Schalter dafür. LYNX SHARE startet oder beendet ihn nicht für dich.

Auch ohne den Modus startet und funktioniert LYNX SHARE ohne Netzwerk vollständig. Beim Start wartet nichts darauf, und eine fehlgeschlagene Update-Prüfung bleibt still.

## Siehe auch

- [Updates, Kanäle und Zurückgehen](/wiki/updates/)
- [Online-Sessions](/wiki/online-sessions/)
- [Kommandozeile](/wiki/command-line/)
- [Das Projekt unterstützen](/wiki/support/)
