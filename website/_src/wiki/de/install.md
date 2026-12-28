---
source: bafb44841f
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Jedes Release hat Builds für Windows, macOS und Linux auf der [Releases-Seite](https://github.com/Ka1-S/LYNX-SHARE/releases). Die Dateien werden von GitHub Actions aus dem getaggten Quellcode gebaut und mit ihrem SHA-256 in `SHA256SUMS.txt` aufgelistet. Die [Download](/download/)-Seite verlinkt die aktuellen.

## Unter Windows installieren

Windows 10 oder 11, 64 Bit.

1. Lade `LYNX-<version>-setup-x64.exe` herunter.
2. Führe sie aus. Sie installiert nur für deinen Benutzer und braucht keine Administratorrechte.
3. SmartScreen warnt möglicherweise, weil die ausführbare Datei noch nicht codesigniert ist. Wähle `More info` und dann `Run anyway`.
4. Starte LYNX SHARE über das Startmenü oder die Desktop-Verknüpfung.

Der Installer macht LYNX SHARE zum Programm, das `.lynx`-Projekte öffnet. Für `.flp`-Dateien bietet er LYNX SHARE unter *Öffnen mit* an, ohne den Standard von FL Studio zu ändern.

Es gibt zwei weitere Wege:

| Weg | Datei oder Ort | Was er bewirkt |
|---|---|---|
| Portables Zip | `LYNX-<version>-windows-x64.zip` | Irgendwo entpacken und `LYNX.exe` ausführen. Es wird nichts installiert. |
| Microsoft Store | [LYNX SHARE im Store](https://apps.microsoft.com/detail/9NQRFBFDCX6N) | Der Store installiert es und hält es aktuell. |

## Unter macOS installieren

macOS 11 Big Sur oder neuer. Eine universelle `LYNX-<version>-macos-universal.dmg` deckt Intel und Apple Silicon ab.

1. Öffne die `.dmg` und ziehe LYNX SHARE in *Programme*.
2. Die App ist von Apple nicht notarisiert und hat keine Developer-ID-Signatur, der erste Start braucht daher einen zusätzlichen Schritt. Klicke in *Programme* mit rechts (oder mit gedrückter Control-Taste) auf LYNX SHARE, wähle *Öffnen* und dann noch einmal *Öffnen*.
3. Versuche unter macOS 15 Sequoia oder neuer, es einmal zu öffnen, gehe dann zu *Systemeinstellungen › Datenschutz & Sicherheit* und klicke auf *Trotzdem öffnen*.

Die Alternative im Terminal:

```
xattr -dr com.apple.quarantine /Applications/LYNX.app
```

macOS fragt beim ersten Aufnehmen nach dem Zugriff auf das Mikrofon.

## Unter Linux installieren

x86_64 mit glibc 2.35 oder neuer (Ubuntu 22.04+, Debian 12+, Fedora 36+, aktuelles Arch oder Manjaro). LYNX SHARE braucht X11 oder XWayland. Audio läuft über PipeWire, JACK oder ALSA, und dafür muss nichts zusätzlich installiert werden.

AppImage (`LYNX-<version>-x86_64.AppImage`):

```
chmod +x LYNX-*.AppImage
./LYNX-*.AppImage
```

Manche Distributionen brauchen libfuse2, um AppImages auszuführen (`libfuse2` unter Ubuntu 22.04, `libfuse2t64` unter 24.04, `fuse2` unter Arch, `fuse-libs` unter Fedora). Beim ersten Start bietet der Einrichtungsassistent an, LYNX SHARE ins Anwendungsmenü aufzunehmen und `.lynx`-Dateien damit zu öffnen. Das kannst du später unter `Optionen › Allgemeine Einstellungen...` umstellen oder im Terminal mit `./LYNX-*.AppImage --menu-entry on` (oder `aus`).

Wenn du libfuse2 lieber nicht installieren möchtest, nimm `LYNX-<version>-linux-x86_64.tar.gz`: entpacken und `./install.sh` ausführen. Das installiert LYNX SHARE für deinen Benutzer unter `~/.local`, mit Menüeintrag, Symbol und dem Dateityp `.lynx`.

Aus derselben `.tar.gz` lässt sich mit `resources/linux/com.lynx_share.LYNX.flatpak.yml` aus dem Quellcode ein Flatpak bauen (beigesteuert von TheAifam5). Es ist noch nicht auf Flathub, du baust es also selbst und für jedes Release neu. Es nutzt PipeWire oder JACK über PipeWire, MIDI über den ALSA-Sequencer und findet Plugins in deinem Home-Ordner sowie die als LinuxAudio-Flatpak-Erweiterungen installierten. Die Schritte stehen in [docs/LINUX.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/docs/LINUX.md#flatpak).

## Wo die Einstellungen liegen

| System | Einstellungsordner |
|---|---|
| Windows | `%APPDATA%\LYNX` |
| macOS | `~/Library/Application Support/LYNX` |
| Linux | `~/.config/LYNX` (oder unter `$XDG_CONFIG_HOME`) |

Der Ordner enthält deine Optionen, die gewählte Sprache (`language.txt`), deine Tastenkürzel (`keys.json`), deine Plugin-Ordner (`plugin-folders.txt`) und die Liste der durchsuchten Plugins (`plugins.xml`).

## Aktualisieren

Beim Start fragt LYNX SHARE bei GitHub die neueste Versionsnummer ab. Über dich wird nichts gesendet. Ist eine neue Version erschienen, zeigt eine Leiste `LYNX SHARE <version> ist verfügbar` mit einer Taste `Neuigkeiten` und einer Update-Taste. `Hilfe › Nach Updates suchen...` fragt jederzeit nach.

| Build | So aktualisiert er sich |
|---|---|
| Windows-Installer | `Aktualisieren` lädt den neuen Installer herunter, fragt nach ungespeicherten Änderungen, installiert und startet neu |
| Portables Windows-Zip | Ab 0.1.36 lädt `Aktualisieren` die neue Version herunter, fragt nach ungespeicherten Änderungen, ersetzt die Programmdateien in ihrem Ordner und startet neu |
| macOS | `Aktualisieren` lädt die neue Version herunter, fragt nach ungespeicherten Änderungen, ersetzt die App und startet neu |
| Linux-AppImage | `Aktualisieren` aktualisiert die AppImage-Datei an Ort und Stelle. Gear Lever und AppImageUpdate können dasselbe von außen |
| Linux-`.tar.gz` | `Herunterladen...` öffnet die Download-Seite |
| Microsoft Store | Der Store aktualisiert es. Dieser Build hat keine eigene Update-Prüfung |

Um die Prüfung abzuschalten, öffne `Optionen › Allgemeine Einstellungen...` und entferne den Haken bei `Automatisch nach Updates suchen`.

## Dateien, die LYNX vom Desktop aus öffnet

Ein Doppelklick auf eine Datei in deinem Dateimanager startet LYNX SHARE damit, wenn das System weiß, dass LYNX SHARE diesen Typ öffnet. Was eingetragen wird, hängt davon ab, wie du es installiert hast.

| System und Installation | Doppelklick öffnet in LYNX SHARE | Nur unter „Öffnen mit“ aufgeführt |
|---|---|---|
| Windows-Installer | `.lynx` und `.lynxpack` (ein Session-Paket) | `.flp`, wenn du im Installer `Offer LYNX SHARE in "Open with" for FL Studio projects (.flp)` angehakt lässt |
| Portables Windows-Zip | `.lynx` und `.lynxpack`, für deinen Benutzer eingetragen, wenn LYNX SHARE zum ersten Mal startet | keine |
| Microsoft Store | `.lynx`, `.flp`, `.mid` und `.midi`, vom Paket deklariert | keine |
| macOS-`.dmg` | `.lynx`, `.flp` und `.mid` sind deklariert, der Finder bietet LYNX SHARE dafür also an | |
| Linux-`.tar.gz` und AppImage-Menüeintrag | `.lynx` | |

Hinweise:

- FL Studio bleibt das Standardprogramm für `.flp`. Um das unter Windows zu ändern, nutze die Auswahl *Öffnen mit* deines Systems.
- Andere Typen, die LYNX SHARE öffnen kann (`.als`, `.flm`, `.dawproject`, `.band`, `.blx`, `.zip`, `.mid`-Projekte und Tracker-Module), öffnest du mit `Datei › Öffnen...` oder indem du sie ins Fenster ziehst. LYNX SHARE trägt sie nicht im System ein. Wenn du einen von Hand in deinem System festlegst, öffnet LYNX SHARE ihn, wenn es mit der Datei gestartet wird.
- Unter Windows und Linux startet ein Doppelklick, während LYNX SHARE schon läuft, ein weiteres LYNX-SHARE-Fenster mit dieser Datei. Unter macOS geht die Datei an das bereits offene Fenster. Siehe [Mehrere Projekte gleichzeitig](/wiki/multi-window/).
- Unter Linux tragen das `install.sh` der `.tar.gz` und `LYNX --menu-entry on` (AppImage) den Typ `.lynx` und den Menüeintrag ein. Ein Flatpak, das du selbst baust, nutzt denselben Typ.
- Ein Doppelklick auf ein Sample oder ein Projekt im Browser ist etwas anderes. Siehe [Browser](/wiki/browser/).

## Entfernen

- Windows-Installer: Deinstalliere LYNX SHARE in der Liste *Apps & Features* von Windows.
- Portables Zip: Lösche den Ordner, in den du entpackt hast.
- Linux-`.tar.gz`: Führe `./install.sh --uninstall` aus.

## Gut zu wissen

- Die Windows-Builds sind unsigniert, bis der Antrag des Projekts auf Codesignierung angenommen ist. Die macOS-App hat nur eine Ad-hoc-Signatur. Linux-Pakete sind nicht signiert.
- Um einen Download zu prüfen, vergleiche seinen SHA-256 mit der Zeile in `SHA256SUMS.txt` auf der Release-Seite.
- Der Installer, das Zip, die `.dmg` und das `.tar.gz` enthalten das Demo-Projekt `Demo.lynx`.
- Wenn du die Update-Leiste mit ihrer Schließen-Taste schließt, wird diese Version übersprungen.

## Verwandt

- [Hier starten](/wiki/getting-started/)
- [Audio einrichten](/wiki/audio-setup/)
- [Fehlerbehebung](/wiki/troubleshooting/)
- [Download](/download/)
- [Updates](/updates/)
- [Updates, Kanäle und Zurückgehen](/wiki/updates/)
- [Datenschutz und Offline-Modus](/wiki/privacy-offline/)
