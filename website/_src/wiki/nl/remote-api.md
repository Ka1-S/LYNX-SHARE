---
source: 55d17b6da5
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
De Remote API is een kleine lokale interface voor scripts, editors en andere programma's. Daarmee kan een programma op je computer het geopende project lezen, afspelen en stoppen, het tempo wijzigen en patterns, kanalen, plugins en de Playlist bewerken. Het is bedoeld voor mensen die hun eigen tools schrijven. Je hebt het niet nodig om muziek te maken.

Het staat standaard uit, en het is niet hetzelfde als de [controllerkoppelingen](/wiki/midi-controllers/) die een knop aan een MIDI-controller binden.

## Zet het aan

1. Open `Opties › Algemene instellingen...`.
2. Vink in het onderdeel `Afstandsbediening` `Andere apps op deze pc LYNX laten bedienen (Remote API)` aan.
3. De regel eronder zegt `Afstandsbediening actief — lokale clients kunnen dit project lezen en bewerken.`

Haal het vinkje weg om het te stoppen. De listener sluit dan en het bestand waarmee programma's hem vinden wordt verwijderd. Een programma dat LYNX SHARE voor je start, kan in plaats daarvan `LYNX_CONTROL_ENABLED=1` instellen.

## Wat eraan veilig is

- Het luistert alleen op `127.0.0.1`, je eigen computer. Niets op het netwerk kan erbij. Zie [Privacy en offlinemodus](/wiki/privacy-offline/).
- Een programma moet bewijzen dat het een geheim kent dat LYNX SHARE elke keer dat de listener start naar een privébestand in de instellingenmap schrijft (`control/connection.json`). Alleen je eigen gebruiker kan dat bestand lezen. Behandel het als een wachtwoord: plak het nooit in een chat of een prompt.
- Een programma dat het project bewerkt, moet zeggen welk project en welke revisie het las. Als je ondertussen iets hebt veranderd, wordt de bewerking geweigerd met de code `changed` en wordt er niets geschreven.
- Wijzigingen worden geweigerd terwijl je opneemt of de muis op een regelaar vasthoudt. De meeste bewerkingen van patterns, kanalen, plugins en de Playlist vereisen ook dat het afspelen gestopt is.
- Elke geaccepteerde bewerking is één stap in de [undo-geschiedenis](/wiki/undo-history/), dus je kunt hem ongedaan maken.

## Voor ontwikkelaars

De volledige beschrijving staat in [docs/REMOTE_CONTROL.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/docs/REMOTE_CONTROL.md): de handshake, elke bewerking, de limieten en de foutcodes. `examples/remote_control.py` in de broncode is een client die alleen de standaardbibliotheek van Python gebruikt. Standaard leest hij alleen de status.

## Gerelateerd

- [MIDI-controllers](/wiki/midi-controllers/)
- [Instellingen](/wiki/settings/)
- [Opdrachtregel](/wiki/command-line/)
