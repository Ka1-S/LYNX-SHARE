---
source: 7a067620a3
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Es gibt zwei Wege, mit anderen an einem Projekt zu arbeiten, und beide stehen unter `Datei › Online-Session`. Ein Paket ist eine Datei, die du an einen Freund schickst, der einen Part zurückschickt. Es braucht kein Netzwerk, kein Konto und keinen Server. Eine Live-Session verbindet alle über das Internet mit dem LYNX-SHARE-Relay, und jede Änderung erreicht alle. Bis zu 4 Personen arbeiten an einem Projekt, du eingeschlossen.

## Ein Projekt an einen Freund schicken

![Projekt senden](/assets/img/wiki/session-send.webp)

1. Öffne das Projekt und wähle `Datei › Online-Session › Projekt senden...`.
2. Gib deinen Namen und den Namen deines Freundes ein.
3. Wähle, was dein Freund behält, wenn die Session endet: `Nur den eigenen Part (empfohlen)` oder `Eine vollständige Kopie des Projekts`.
4. Speichere die `.lynxpack`-Datei.
5. Schicke die Datei, wie du willst: per E-Mail, über einen gemeinsamen Ordner, per USB-Stick.

Das Paket enthält das Projekt, jedes Sample und jede Aufnahme, die es nutzt, sowie Audio-Renders („Platzhalter“) der Parts, die ein Plugin von Drittanbietern benutzen. Dein Freund hört diese Parts, ohne deine Plugins zu besitzen.

## Einen Part aufnehmen und zurückschicken

Der Freund macht Folgendes:

1. Öffne die `.lynxpack` mit `Datei › Öffnen...`. Eine Zusammenfassung zeigt, wer sie geschickt hat und welche Mixer-Inserts und Playlist-Spuren dir gehören. Klicke auf `Öffnen`.
2. Füge auf deinen Inserts und Playlist-Spuren eigene Channels, Patterns und Audio hinzu. Das Material des Hosts bleibt unverändert.
3. Wähle `Datei › Online-Session › Meinen Part zurücksenden...` und schicke das neue Paket an den Host.

Jeder Gast bekommt eine Farbe, 20 Mixer-Inserts und 16 Playlist-Spuren.

## Einen Part zusammenführen

Der Host macht Folgendes:

1. Öffne das Projekt, das verschickt wurde.
2. Wähle `Datei › Online-Session › Part zusammenführen...` und such das Paket aus, das dein Freund zurückgeschickt hat.
3. Die Channels, Patterns, Noten, Clips und Inserts des Freundes werden in seiner Farbe hinzugefügt. An deinen Sachen ändert sich nichts.

Das Zusammenführen ist ein einziger Rückgängig-Schritt. Ein neuerer Part vom selben Freund ersetzt den früheren.

## Eine Live-Session starten oder ihr beitreten

![Live-Session starten](/assets/img/wiki/session-start.webp)

Der Host startet die Session:

1. Öffne das Projekt und wähle `Datei › Online-Session › Live-Session starten...`.
2. Gib deinen Namen ein.
3. Wähle unter `Gäste dürfen bearbeiten` entweder `Nur die eigenen Kanäle, Patterns, Inserts und Zeilen (empfohlen)` oder `Alles`. Wähle unter `Wenn die Session endet, behalten Gäste` ihren eigenen Part oder eine vollständige Kopie.
4. Klicke auf `Start`, kopiere dann den Einladungscode und schicke ihn an bis zu 3 Personen.
5. Wenn jemand beitreten möchte, klicke auf `Hereinlassen`.

Ein Gast tritt bei:

1. Wähle `Datei › Online-Session › Live-Session beitreten...`.
2. Gib deinen Namen ein, füge den Einladungscode ein und klicke auf `Beitreten`.
3. Warte, bis der Host dich hereinlässt. Das Projekt des Hosts öffnet sich.

## Während einer Live-Session

![Session-Chat](/assets/img/wiki/session-chat.webp)

Das Menü `Datei › Online-Session` hat diese Befehle, solange eine Session läuft:

| Befehl | Was er tut |
|---|---|
| `Session-Chat...` | Öffnet den Chat. Der Menüeintrag zeigt die Zahl ungelesener Nachrichten |
| `Dem Transport der Session-Leitung folgen` | Für Gäste: Wiedergabe, Stopp und Position folgen dem Host |
| `Personen und Rechte...` | Für den Host: was jede Person ändern darf und was jede am Ende behält |
| `Plugins mit Gästen teilen...` | Für den Host: welche deiner Plugins die Gäste nutzen dürfen. Der Menüeintrag zeigt, wie viele geteilt sind |
| `Einladungscode anzeigen...` | Für den Host: zeigt den Code erneut, mit einem Button `Kopieren` |
| `Live-Session beenden` | Für den Host. Alle verlassen die Session, und der Code funktioniert nicht mehr |
| `Live-Session verlassen` | Für einen Gast. Dein Part des Projekts bleibt bei dir |

Der Chat behält die letzten 300 Nachrichten. Wer spät beitritt oder nach einem Verbindungsabbruch zurückkommt, bekommt sie vom Host. Der Chat wird nicht mit dem Projekt gespeichert: Wenn die Session endet, ist er weg, also kopiere vorher, was du behalten willst.

Unter `Personen und Rechte...` bekommt jede Person eine von vier Rollen: `Die eigenen Kanäle, Patterns, Inserts und Zeilen`, `Die eigenen Parts + Tempo und Projekteinstellungen`, `Alles` oder `Nur zuhören (keine Änderungen)`. Eine Berechtigung auszuschalten löscht nie etwas. Die fünfte Wahl, `Aus der Session entfernen`, nimmt die Person aus der Session. Standardmäßig bekommt die Session dann einen neuen Einladungscode für neue Beitritte, und wer noch drin ist, macht weiter; `Denselben Code behalten` behält den alten.

### Grenzen des Chats

`Session-Chat...` ist ein reiner Textchat für die Personen in der Session. Seine Grenzen:

- Eine Nachricht fasst höchstens 600 Bytes. Längerer Text wird abgeschnitten, nie mitten in einem Zeichen. Buchstaben wie ä oder 例 brauchen mehr als ein Byte, in solchen Schriften passen also weniger Zeichen in eine Nachricht.
- Steuerzeichen werden entfernt, und Leerzeichen und leere Zeilen am Anfang und am Ende fallen weg.
- Jeder Computer behält die letzten 300 Zeilen. Ein Gast, der spät beitritt, bekommt die letzten 60.
- Nichts wird gespeichert. Der Chat gehört nicht zum Projekt und ist weg, wenn die Session endet oder du sie verlässt. Kopiere alles, was du behalten willst.
- Die Nachricht eines Gasts geht zuerst an den Host und kommt in der Reihenfolge des Hosts zu allen zurück. Bist du nicht verbunden, sagt der Chat, dass die Nachricht nicht gesendet wurde.

## Plugins, die die anderen nicht haben

Ein Channel oder Insert, dessen Plugin auf deinem Computer nicht installiert ist, spielt einen Platzhalter und zeigt im Channel Rack und im Mixer ein bernsteinfarbenes Abzeichen `R`.

- In einem Paket sind die Platzhalter Audio-Renders, die beim Speichern des Pakets erstellt werden. Sie folgen Clips, die du verschiebst, aber nicht Änderungen an den Noten eines Plugins, das du nicht hast. Bitte dessen Besitzer um ein neues Paket.
- In einer Live-Session werden Parts, die ein Plugin nutzen, das jemand nicht hat, von der Person gerendert, die es hat, und als Audio an die anderen gestreamt.

## Deine Plugins mit den Gästen teilen

In einer Live-Session kann der Host die Gäste Plugins nutzen lassen, die nur der Host hat.

Der Host geht so vor:

1. Wähle `Datei › Online-Session › Plugins mit Gästen teilen...`.
2. Hake die Plugins an, die geteilt werden sollen. `In Ihren Plugins suchen` schränkt die Liste ein. Nichts wird geteilt, solange du es nicht anhakst.

Ein Gast geht so vor:

1. Öffne das Plugin-Menü eines deiner Channels oder Effekt-Slots. Die geteilten Plugins stehen zuerst, unter `Auf dem Computer von <host>`.
2. Wähle eines. Sein Fenster listet die Parameter des Plugins als Slider auf, mit `Parameter suchen`.
3. Füge Noten hinzu und bewege die Slider. Das Fenster zeigt `Wird aktualisiert...`, während der Rechner des Hosts rendert, danach `Aktuell`.

- Das Plugin bleibt auf dem Rechner des Hosts und läuft unter der Lizenz des Hosts. LYNX SHARE sendet nie das Plugin, seine Dateien, seine Presets oder seine Lizenz.
- Der Gast hört ein Render, das den Noten und Werten nach einem Moment folgt. Es wird nicht live gespielt, und der Gast bekommt nicht das eigene Fenster des Plugins.
- Ist der Host nicht da, spielt das letzte Render. Das Teilen endet mit der Session, und das letzte Render bleibt.
- Ein Gast mit der Rolle `Nur zuhören (keine Änderungen)` kann geteilte Plugins nicht nutzen.
- Manche Plugin-Lizenzen erlauben es anderen Personen nicht, das Plugin zu bedienen, auch nicht aus der Ferne. Prüfe jede Lizenz, bevor du teilst.

Kosten und Grenzen:

- Der Rechner des Hosts erledigt die ganze Arbeit. Er spielt die Noten jedes Gasts durch das geteilte Plugin, rendert den Klang und schickt das Audio an den Gast. Ein langsamer Host oder ein schweres Plugin bremst das Rendern für alle, die es nutzen, und kostet CPU beim Host, während die Gäste bearbeiten.
- Die Slider-Bewegungen eines Gasts werden gesammelt und einige Male pro Sekunde geschrieben, nicht bei jeder Mausbewegung. Der Host nimmt von jedem Gast höchstens 40 Parameteränderungen pro Sekunde an, mit einem kurzen Schub von bis zu 120. Darüber hinaus werden Änderungen abgelehnt, bis sich das Kontingent wieder füllt, ein sehr schneller Sweep kann also in Stufen ankommen.
- Der Host kann höchstens 32 Plugins gleichzeitig teilen. Ein Plugin listet höchstens 1024 Parameter auf.
- Nur Noten, Automation und Parameterwerte von 0 bis 1 gehen zum Host. Der eigene gespeicherte Zustand eines Plugins, Presets und Dateien nicht.
- Der Gast hört ein Render, eine Änderung ist also nach einem Moment zu hören. Der Editor zeigt `Gespielt von <host>`, und seine Statuszeile zeigt `Wird aktualisiert...`, während der Host rendert.

## Was über das Netzwerk geht

Pakete sind Dateien. Nichts wird irgendwohin hochgeladen.

Eine Live-Session verbindet sich nur, solange du in einer bist. Alles läuft über das Relay `relay.lynx-share.com`, Ende-zu-Ende-verschlüsselt mit einem Schlüssel, der aus dem Einladungscode stammt. Das Relay gibt die Daten weiter, ohne sie lesen zu können. Es sieht deine IP-Adresse, wann du verbunden warst und wie viele Bytes durchgingen. Die anderen Personen in der Session sehen deinen Namen, deine Änderungen, die Samples, die dein Part nutzt, und ob du gerade abspielst oder aufnimmst. Deine IP-Adresse sehen sie nicht. Details stehen in der [Datenschutzerklärung](https://github.com/Ka1-S/LYNX-SHARE/blob/main/PRIVACY.md).

## Gut zu wissen

- `Nur den eigenen Part` ist eine Höflichkeit unter Musikern, kein Kopierschutz. Das Paket ist ein normales Zip.
- Alle in einer Session sollten LYNX SHARE 0.1.33 benutzen. Ein Gast mit 0.1.32 kann beitreten und bearbeiten, spielt einen Insert mit ausgeschalteten Effekten aber mit eingeschalteten Effekten und zeigt keine angehefteten Spuren und keine Spur- und Insert-Notizen; die 0.1.33-Seite zeigt einen Hinweis zum Aktualisieren. Bei einer Session, die mit 0.1.32 gehostet wird, bleiben Effektschalter, angeheftete Spuren und Notizen eines Gasts mit 0.1.33 nicht erhalten. Ein Gast mit 0.1.31.x behält außerdem sein eigenes Tempo und seine eigenen Projekteinstellungen, und der Host wird darauf hingewiesen. Die Zusammenfassung des Pakets warnt, wenn die Versionen abweichen.
- In einer Live-Session noch nicht geteilt: VCAs, die Hauptlautstärke, Modulatoren, das Clip-Raster, Grooves, Mix-Snapshots und das Aussehen des Masters. Eine Änderung daran bleibt auf deinem Computer, und ein Hinweis sagt das beim ersten Mal.
- Ein Gast, dessen Verbindung abbricht, verbindet sich von selbst neu und behält seine Änderungen.
- Wenn LYNX SHARE beim Host während einer Session geschlossen wird, bietet der nächste Start an, sie fortzusetzen, und die Gäste verbinden sich von selbst neu.
- Wenn sich das LYNX SHARE eines Gasts während einer Session schließt, fragt der nächste Start, ob du wieder beitreten willst. `Wieder einsteigen` bringt dich als dieselbe Person zurück, mit deinem Part und allem, was du geändert hattest. Das funktioniert 12 Stunden lang.
- Die Linux-Version kann seit 0.1.26 eine Live-Session hosten.
- In einer Live-Session holen Rückgängig und Wiederholen nur deine eigenen Änderungen zurück.
- Jeder mit dem Einladungscode kann um Beitritt bitten, aber erst nachdem der Host ihn hereingelassen hat.
- Im Offline-Modus (`Optionen › Allgemeine Einstellungen...`, `Offline-Modus`) verbindet sich LYNX SHARE nicht, daher kannst du keine Live-Session starten oder ihr beitreten. Ein Projekt als Paket zu senden funktioniert weiterhin.

## Siehe auch

- [Was nur LYNX SHARE kann: Online-Sessions](/why/#online)
- [Dateiformate](/wiki/file-formats/)
- [Plugins](/wiki/plugins/)
- [Rückgängig und Verlauf](/wiki/undo-history/)
- [Fehlerbehebung](/wiki/troubleshooting/)
- [Mehrere Projekte gleichzeitig](/wiki/multi-window/)
