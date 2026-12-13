---
source: 5fd4d910c0
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Zwei Werkzeuge führen den Ton aus LYNX SHARE zu echter Hardware. `Ziel des Audioausgangs` schickt ein Insert an die Ausgänge deines Audio-Interfaces. `Hardware Insert` ist ein Effekt, der den Ton hinausschickt, wieder hereinholt und mit dem Rest des Mixes in Einklang bringt.

Beide brauchen ein Audiogerät mit mehr als einem Ausgang oder Eingang. Wähle es zuerst unter [Audio einrichten](/wiki/audio-setup/).

## Ein Insert an einen Ausgang senden

1. Öffne den [Mixer](/wiki/mixer/) und wähle ein Insert.
2. Klicke im Effektbereich unten auf das Ausgangsfeld. Sein Menü trägt die Überschrift `Ziel des Audioausgangs`.
3. Öffne `An Hardware-Ausgang senden (optional)`. Beim Master heißt es `Hardware-Ausgang`.
4. Wähle ein `Stereopaar` oder unter `Mono (ein Ausgang)` einen einzelnen Ausgang.

Das Insert spielt weiterhin über den Master. Der Hardware-Ausgang ist eine zusätzliche Kopie seines Signals hinter dem Fader. Sie wird verzögert, damit sie mit dem Master im Takt bleibt.

Für einen einzelnen Ausgang hat jeder Kanal ein kleines Menü:

| Auswahl | Was hinausgeht |
|---|---|
| `Summe aus L + R (mono)` | Links und rechts gemischt. Ein zentrierter Klang behält seinen Pegel |
| `Nur linke Seite` | Die linke Seite |
| `Nur rechte Seite` | Die rechte Seite |

`Zurück zu nur Master` entfernt den zusätzlichen Ausgang. Beim Master führt `Zurück zum Standardausgang` zum ersten Paar zurück, und `(keine)` schaltet den eigenen Ausgang des Masters aus. Eine Wahl, die das Gerät nicht hat, wird als `(fehlt)` angezeigt. Der Hinweis unter der Liste erinnert dich, wenn dein Gerät nur 2 Ausgänge hat.

Nutze das für Kopfhörermixe, Monitor-Controller und Live-Setups. `Datei › Exportieren` kann auch alle in eine Datei schreiben: Stelle im Exportfenster `Kanäle` auf `Hardware-Ausgänge, je ein Kanal (LYNX)`.

## Eine Spur durch Outboard-Geräte schicken

`Hardware Insert` ist ein Extra von LYNX SHARE. Lege es wie jeden Effekt in einen Effekt-Slot.

| Regler | Was er tut |
|---|---|
| `Senden`, `Return` | Pegel hinaus und Pegel zurück, jeweils 24 dB in beide Richtungen |
| `Dry/Wet` | `Dry/Wet` auf dem Standardwert sendet nur den Return. Dreh es herunter, um das Original beizumischen |
| `Invertieren` | Dreht die Phase des Returns um |
| `Ausgang`, `Output mono` | Der Geräteausgang, an dem dein Gerät hängt, als Paar oder mono |
| `Eingang`, `Input stereo` | Der Geräteeingang, auf dem der Return zurückkommt, als Paar oder als einzelner Kanal |
| `Ping` | Misst die Round-Trip-Zeit |

Mach das einmal pro Aufbau:

1. Verkabele den Ausgang mit deinem Gerät und das Gerät zurück mit einem Eingang.
2. Wähle `Ausgang` und `Eingang`. Bis du das tust, sagt der Editor `Ausgang und Eingang wählen, an die Ihr Gerät angeschlossen ist`.
3. Klicke auf `Ping`. LYNX SHARE schickt ein paar Klicks hinaus und lauscht am Return darauf. Das Fenster zeigt die Round-Trip-Zeit in Samples und in Millisekunden, dann `Gemessen: Verzögerung ausgeglichen`.

Die Round-Trip-Zeit wird als Verzögerung des Plugins gemeldet, sodass die anderen Spuren um denselben Betrag verzögert werden und alles im Takt bleibt. Schlägt ein Ping fehl, sagt das Fenster warum: Es kam kein Klick zurück (prüfe das Kabel und den Return-Pegel), Klicks fehlten oder die Round-Trip-Zeit war nicht stabil.

Änderst du das Audiogerät oder die Puffergröße, passt die gemessene Zeit nicht mehr. LYNX SHARE fragt `Jetzt pingen` oder `Später`, wenn es das bemerkt, und das Insert meldet `Für ein anderes Audio-Setup gemessen`.

## Exporte

Geräte können nicht schneller laufen als der Song, deshalb schickt ein normaler Export das trockene Signal durch ein Hardware Insert, weiterhin verzögert, damit es ausgerichtet bleibt. Um den Return in der Datei zu behalten, hake im Exportfenster `In Echtzeit über die Hardware rendern` an. Der Export dauert dann so lang wie der Song, und der Transport darf nicht angefasst werden. Siehe [Export](/wiki/exporting/).

## Siehe auch

- [Mixer](/wiki/mixer/)
- [Audio einrichten](/wiki/audio-setup/)
- [Aufnahme](/wiki/recording/)
