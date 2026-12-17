---
source: 547ea287b0
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![Die Seite Audio im Einstellungsfenster, noch ohne gewähltes Ausgabegerät](/assets/img/wiki/settings-audio.webp)

Auf der Seite Audio im Einstellungsfenster legst du fest, wohin der Ton geht und woher Aufnahmen kommen. Du öffnest sie mit `Optionen › Audioeinstellungen...`. Der Einrichtungsassistent (`Optionen › Einrichtungsassistent (Sprache, Audio, Plugin-Ordner)...`) testet ebenfalls den Audioausgang.

## Ton ausgeben

1. Öffne `Optionen › Audioeinstellungen...`.
2. Wähle einen `Treiber`. Der Hinweis unter dem Feld sagt, wofür dieser Treiber taugt.
3. Wähle ein `Ausgabegerät`.
4. Klicke auf `Testton abspielen`.
5. Lies den Bereich `Status`. Er zeigt den laufenden Treiber, die Samplerate und die Ausgabelatenz, oder `Kein Audiogerät geöffnet: ein Ausgabegerät wählen.`

## Treiber

Das Feld `Treiber` listet die Treibertypen deines Systems auf.

| System | Treiber | Was er tut |
|---|---|---|
| Windows | Windows Audio (shared) | Andere Programme behalten ihren Ton. Windows mischt alle Programme in festen Schritten, deshalb kann der Puffer nicht unter diesen Schritt fallen |
| Windows | Windows Audio (shared, low-latency period) | Ebenfalls geteilt, fordert von Windows aber eine kürzere Mischperiode an. Nur manche Treiber unterstützen das |
| Windows | Windows Audio (exclusive, lowest latency) | LYNX SHARE nutzt das Gerät allein. Andere Programme sind stumm, solange es spielt |
| Windows | DirectSound (legacy) | Alter Windows-Audiopfad mit hoher Latenz. Für den Fall, dass die anderen versagen |
| Windows | ASIO | Treiber mit niedriger Latenz. Der ASIO-Treiber eines Herstellers funktioniert mit dessen eigenem Gerät |
| Windows | LYNX ASIO (built in) | Der eigene ASIO-Treiber von LYNX SHARE, für jedes Gerät, Wiedergabe und Aufnahme. Mit `Treibereinstellungen...` wählst du den geteilten oder exklusiven Modus und die Geräte |
| macOS | Core Audio | Das systemeigene Audio, mit anderen Programmen geteilt |
| Linux | PipeWire (native) | LYNX SHARE spricht direkt mit PipeWire. `System default` folgt dem Ausgang, den du in den Soundeinstellungen des Systems gewählt hast |
| Linux | JACK / PipeWire | Für einen laufenden JACK-Server oder PipeWire mit `pipewire-jack` |
| Linux | ALSA | Spricht direkt mit der Soundkarte. `default` oder `pipewire` teilen das Gerät, ein `hw:`-Gerät belegt die Karte allein für LYNX SHARE |

Unter Linux öffnet der erste Start das erste von PipeWire, JACK und ALSA, das Geräte hat. Eine gespeicherte Wahl bleibt erhalten.

`JACK / PipeWire` braucht einen laufenden JACK-Server (jackd oder jackdbus) oder PipeWire mit `pipewire-jack`. Wähle `ALSA` und ein `hw:`-Gerät für die niedrigste Latenz direkt zur Soundkarte. Die Linux-Anleitung, [docs/LINUX.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/docs/LINUX.md), nennt die Einzelheiten: die Einrichtung der Echtzeitpriorität, den Flatpak-Hinweis (es hat keinen eigenständigen JACK-Client) und wie LYNX SHARE in den Werkzeugen von PipeWire erscheint.

## Die Einstellungen auf der Seite

| Einstellung | Was sie tut |
|---|---|
| `Treiber` | Der Treibertyp, aus der Tabelle oben |
| `Ausgabegerät` | Wo der Master abspielt |
| `Eingabegerät` | Die Quelle für Audioaufnahmen und für die Eingänge der Mixer-Inserts. Standardmäßig `(keine)` |
| `Samplerate` | Die Raten, die das Gerät anbietet |
| `Puffergröße` | Die Größen, die das Gerät anbietet, jeweils mit ihrer Latenz in Millisekunden. Kleinere Puffer reagieren beim Spielen schneller. Größere geben der CPU mehr Luft, mit weniger Knacksern |
| `Treibereinstellungen...` | Öffnet das eigene Fenster des Treibers (ASIO-Treiber) |
| `Testton abspielen` | Spielt einen Testton über das Ausgabegerät |
| `Eingangsaudio aufnehmen` | Nimmt die ersten beiden Eingangskanäle in einem neuen Insert auf, wenn kein Insert scharfgeschaltet ist |
| `Dateiformat` | Aufnahmen sind WAV 24-Bit oder WAV 32-Bit Float, mit der Samplerate des Geräts |
| `Round Trip messen` | Spielt 8 Klicks vom `Ping-Ausgang` zum `Ping-Eingang` über ein Kabel oder Loopback und misst die Verzögerung, damit Takes dort landen, wo du gespielt hast. Kommen die Klicks zu leise zurück (etwa bei einem fast ganz heruntergedrehten Kopfhörerausgang), folgt 3 Sekunden lang ein leises Rauschen, und die Verzögerung wird daraus bestimmt |
| `Bei jedem Öffnen des Geräts neu messen` | Für ein Loopback, das angeschlossen bleibt: Der Round Trip kann sich bei jedem Treiberstart etwas ändern, daher läuft die Messung eine Sekunde nach dem Öffnen des Geräts erneut. Standardmäßig aus, weil dabei die Klicks auf dem Ping-Ausgang laufen |
| `Feinabstimmung (Samples)` | Verschiebt jeden neuen Take. Positive Werte liegen in der Playlist früher |
| `Metronom-Spur` | Die Mixer-Spur, über die das Metronom läuft. `---` ist der Master. Der Klick ist nie in einem Export |
| `Abgeschnittene Noten beim Transport spielen` | Spielt Noten, die über die Startposition hinausgehen |
| `Plugins beim Transport zurücksetzen` | Löscht die Ausklänge der Effekte, wenn die Wiedergabe startet oder springt |

## Render ahead

`Vorausberechnen (weniger CPU bei kleinen Puffern)` ist standardmäßig an. Es steht im Bereich `CPU` der Audio-Seite, zusammen mit `Smart Disable` und den Multithreading-Optionen. Es ist ein Extra von LYNX SHARE, keine Einstellung von FL Studio.

Ein kleiner Puffer ist gut zum Spielen, lässt dem Computer aber sehr wenig Zeit für jedes Stück Ton. Ein schweres Projekt kann dann knistern, obwohl seine durchschnittliche Last niedrig ist. Render ahead gibt den langsamen Teilen mehr Luft.

Ist es an, werden die Teile des Projekts, die niemand live spielt, etwas früher auf einem anderen Thread gerendert und in eine Warteschlange gelegt. Der Audio-Callback, der Code, den das Soundgerät aufruft, muss dann nur noch den Live-Teil spielen und das Fertige dazumischen. Der Klang ist Bit für Bit derselbe wie ohne. Es ändert nur, wann die Arbeit erledigt wird.

Manches bleibt immer in Echtzeit, damit du es sofort hörst:

- Inserts mit einem Audioeingang, einem Hardware-Ausgang oder einem Hardware-Insert sowie Inserts, die aufnehmen
- die Kanäle, die du gerade spielst: die gewählten Kanäle, die Noten von einem MIDI-Keyboard, alles, was du eben gespielt hast
- der Master und alles, was die Live-Teile speisen, etwa Sends
- das Metronom und die Plugin-Fenster, die Live-Pegelanzeigen zeigen

Bei allem anderen hörst du eine Änderung, die während des Spielens gemacht wird, etwas verspätet: eine Reglerbewegung, eine Faderbewegung, eine Note, die du in einem Pattern bearbeitest, oder das eigene Fenster eines Plugins. Höchstens etwa 25 ms. Solange du weiter an einem Regler drehst, schrumpft die Verzögerung auf etwa einen Puffer und wächst eine Viertelsekunde nach dem Loslassen wieder an.

Stoppen oder Springen im Song verwirft, was vorab gerendert wurde. Offline-Exporte nutzen Render ahead nie.

Schalte es aus, wenn eine Änderung bei großem Puffer im selben Moment zu hören sein soll oder wenn du etwas gegen den reinen Echtzeitpfad testen willst. Läuft dein Projekt bei deiner Puffergröße schon gut, wirst du keinen Unterschied sehen.

Eine Anzeige auf dem Bildschirm, die zeigt, wann Render ahead arbeitet, gibt es noch nicht.

## Wenn kein Ton kommt

- Sieh zuerst auf `Status`. Ist kein Gerät geöffnet, wähle ein Ausgabegerät.
- Probiere einen anderen Treiber. Unter Windows lässt `Windows Audio (gemeinsam)` anderen Programmen ihren Ton, und `DirectSound (veraltet)` gibt es für den Fall, dass die anderen versagen.
- Prüfe den Master-Fader im [Mixer](/wiki/mixer/) und den Regler `MASTER` in der Werkzeugleiste.
- Im Pattern-Modus spielt nur das aktuelle Pattern. Ist es leer, hörst du nichts. Drücke `L` für den Song-Modus.
- Wenn der Ton unter Linux aussetzt, zeigt `Status`, ob der Audio-Thread Echtzeitpriorität bekommen hat. Die Lösung steht unter [Fehlerbehebung](/wiki/troubleshooting/).

## Wenn das Audiogerät stoppt

Ein Audio-Interface kann mitten in einer Session verschwinden: Ein USB-Kabel wird gezogen, ein Treiber startet neu oder das System entfernt das Gerät. LYNX SHARE beobachtet das und lässt dich nicht im Ungewissen.

Das passiert:

1. LYNX SHARE zeigt einen Hinweis, `The audio device {name} stopped`, mit dem Namen des Geräts.
2. Hast du aufgenommen, stoppt die Aufnahme und der Take bleibt erhalten. Der Hinweis sagt es: `Recording stopped and the take is kept.` Was die Datei erreicht hat, bevor das Gerät verschwand, steckt im Take.
3. Das System schaltet währenddessen vielleicht auf seinen Standardausgang um. LYNX SHARE sieht das nicht als deine Wahl an.
4. Wird das Gerät wieder aufgelistet, öffnet LYNX SHARE es erneut mit dem Treiber, der Samplerate und der Puffergröße, die es hatte. Es versucht das etwa alle 2 Sekunden und gibt nach etwa 20 Sekunden auf. Ein zweiter Hinweis lautet `{name} is back: LYNX SHARE uses it again`.

Wählst du selbst in `Optionen › Audioeinstellungen...` ein anderes Gerät, während das erste fehlt, bleibt diese Wahl bestehen. LYNX SHARE schaltet nicht von selbst zurück.

Öffnet es nicht von allein wieder:

- Prüfe, ob das Gerät unter `Ausgabegerät` erscheint. Wähle es erneut und klicke auf `Testton abspielen`.
- Probiere das Kabel und einen anderen USB-Port, dann `Geräteliste aktualisieren` auf der MIDI-Seite für MIDI-Geräte.
- Bei einem Treiber, der einen Neustart braucht (zum Beispiel nach einem Update), wähle das Gerät nach dem Neustart des Treibers oder des Computers erneut.

MIDI-Geräte folgen derselben Idee. Ein Keyboard, das du später ansteckst, erscheint ohne Neustart in der Liste `Eingabegeräte`.

Beendet sich LYNX SHARE, während es ein Gerät öffnet, zum Beispiel weil der Treiber hängt, vermerkt der nächste Start das nach der Meldung über das unerwartete Ende: `It stopped while the audio device {name} was opening, so LYNX SHARE started with the default device this time.` Wähle das Gerät in `Optionen › Audioeinstellungen...` erneut, wenn sein Treiber funktioniert. Mehr steht unter [Fehlerbehebung](/wiki/troubleshooting/).

## Gut zu wissen

- ASIO gibt es nur unter Windows.
- Mit `Windows Audio (gemeinsam)` ist der kleinste Puffer der Mischschritt des Systems. Der Hinweis unter dem Feld `Treiber` nennt den Wert für dein Gerät. Für niedrigere Latenz nimm den exklusiven Modus oder einen ASIO-Treiber.
- Mit PipeWire reicht der Puffer von 32 bis 2048 Samples und die Samplerate von 44,1 bis 192 kHz. Behält PipeWire seine eigene Rate, resampelt es den Stream von LYNX SHARE.
- Wird mit PipeWire ein benanntes Gerät abgesteckt, fällt LYNX SHARE auf `System default` zurück und behält die Puffergröße.
- Öffnet PipeWire das Gerät, fragt LYNX SHARE aber nie nach Audio, meldet eine Nachricht das nach anderthalb Sekunden. Das passiert, wenn kein Sitzungsmanager (WirePlumber) läuft, der die Streams verbindet. Starte ihn, zum Beispiel mit `systemctl --user start wireplumber`, oder wähle ALSA.
- `Status` zeigt auch die CPU-Last des Audios und zählt Aussetzer (Buffer Underruns). Ist ein Eingang geöffnet, zeigt es die Eingangslatenz und die Gesamtlatenz (Round Trip): die gemessene, wenn `Round Trip messen` für dieses Setup ein Ergebnis hat, sonst die Angaben des Treibers.
- Treiber melden oft weniger Verzögerung, als tatsächlich vorhanden ist. ASIO4ALL mit einem USB-Interface lässt etwa 4 ms weg, und `Windows Audio (gemeinsam)` kann viel mehr weglassen. Ohne Messung landen Takes dann um so viel zu spät. Miss den Round Trip einmal pro Treiber, Gerät, Samplerate und Puffergröße mit einem Kabel oder Loopback von einem Ausgang zu einem Eingang. Ohne Loopback kann nichts ihn messen, und es gelten die Angaben des Treibers.
- ASIO4ALL merkt sich seine Geräteauswahl für jedes Programm. Bleibt LYNX SHARE mit ASIO4ALL stumm, klicke auf `Treibereinstellungen...` und schalte dort dein Interface ein.
- Um auf einem Mac mit einem Gerät aufzunehmen und über ein anderes abzuspielen (zum Beispiel ein USB-Mikrofon und die eingebauten Lautsprecher), fasse beide in Audio-MIDI-Setup zu einem zusammen: `+` › `Aggregatgerät erstellen`, beide Geräte ankreuzen und `Drift-Korrektur` für das Gerät einschalten, das nicht die Taktquelle ist. Wähle dann das Aggregatgerät als `Output device` und `Input device`. Zwei getrennte Geräte behalten ihren eigenen Takt und laufen bei langen Aufnahmen auseinander, was knacken kann.
- Bluetooth-Kopfhörer und -Lautsprecher fügen eine eigene Verzögerung hinzu, oft 100 bis 300 ms, die der Treiber nicht meldet, und viele Headsets schalten in einen Modus mit geringer Qualität, solange ihr Mikrofon offen ist. Nimm über kabelgebundene Kopfhörer oder den Ausgang deines Interfaces auf und spiele live darüber; zum Anhören ist Bluetooth in Ordnung.
- Du kannst die Treiber und Geräte auflisten, ohne das Fenster zu öffnen. Siehe `--devices` unter [Kommandozeile](/wiki/command-line/).

## Von FL Studio kommend: seine Puffer-Optionen

Die Audioeinstellungen von FL Studio haben vier Puffer-Schalter. LYNX SHARE hat keinen davon, aus diesen Gründen:

| FL Studio | In LYNX SHARE |
|---|---|
| `Mix in buffer switch` (ASIO) | Immer an: LYNX SHARE mischt im Buffer-Switch des Treibers |
| `Triple buffer` (ASIO) | `Vorausberechnen (weniger CPU bei kleinen Puffern)` verwenden (standardmäßig an) oder einen größeren Puffer. Beides hält Knackser nahe voller CPU-Last fern |
| `Use hardware buffer` (Primary Sound Driver) | Windows mischt DirectSound seit Vista nicht mehr in Hardware |
| `Use 32-bit buffer` (Primary Sound Driver) | `Windows Audio` und ASIO laufen bereits in 32-Bit-Float. `DirectSound (veraltet)` bleibt bei 16 Bit |

## Siehe auch

- [Einstellungen](/wiki/settings/)
- [Aufnahme](/wiki/recording/)
- [MIDI-Controller](/wiki/midi-controllers/)
- [Fehlerbehebung](/wiki/troubleshooting/)
- [Performance-Tipps](/wiki/performance-tips/)
- [An Outboard-Geräte senden](/wiki/hardware-outputs/)
