---
source: 70af28b5b5
review: machine-translated, native review due in 0.1.36 (round 190yq)
---
De Audio-editor toont één stuk audio als golfvorm of als spectrogram. De functies volgen die van Edison in FL Studio. Je selecteert een deel, bewerkt het en stuurt het resultaat naar de [Playlist](/wiki/playlist/) of naar een Sampler-kanaal. Je bewerkingen blijven in de editor tot je ze verstuurt of opslaat.

## Openen

| Waar | Wat opent |
|---|---|
| `Beeld › Audio-editor` | De sample van het geselecteerde Sampler-kanaal, of een lege editor als er geen samplekanaal is geselecteerd. Er is geen standaardtoets; stel er een in via het beheer van [Sneltoetsen](/wiki/shortcuts/) (`Audio-editor openen`) |
| `Bewerken › Audio-editor...` | Een lege editor, om in op te nemen of een bestand te openen |
| Channel Rack, rechtsklik op de naam van een Sampler-kanaal › `Sample bewerken in de audio-editor...` | De sample van dat kanaal |
| Sampler-pagina, rechtsklik op de golfvorm › `Bewerken in de audio-editor` | De sample van dat kanaal. Zie [Kanaalinstellingen](/wiki/channel-settings/) |
| Playlist, menu van een audioclip › `Sample bewerken` | De sample van de clip |
| Browser, menu van een sample › `Bewerken in de audio-editor...` | Dat bestand |
| Mixer, menu van een insert › `Audio-editor (deze insert opnemen)...` | Een editor die is ingesteld om die insert op te nemen |
| Menu van de opnameknop › `Opnemen in de audio-editor...` | Een lege editor |

In de indeling Clip-launch opent de knop `Bewerken` in de Clip View van een audioclip de sample in het editorvenster.

## Selecteren

1. Sleep over de golfvorm om een deel te selecteren.
2. `Shift`+klik verplaatst de dichtstbijzijnde rand van de selectie naar de klik.
3. `Ctrl`+klik plaatst de cursor zonder een selectie te maken.
4. Dubbelklikken selecteert de regio onder de muis. Is daar geen regio, dan selecteert het het stuk tussen de markeringen eromheen, of alles.
5. `Ctrl+A` selecteert alles. `Esc` heft de selectie op.

De hulpmiddelen werken op de selectie, of op de hele audio als er niets is geselecteerd. `Knippen`, `Delete`, `Trimmen` en `Stilte` hebben een selectie nodig.

Het wiel zoomt rond de muis en `Shift`+wiel scrolt. `Beeld › Wiel scrolt (LYNX)` wisselt dit om: het wiel scrolt en `Ctrl`+wiel zoomt.

## Het menu Edit

De menuknop van de editor heeft `Bestand`, `Formaat`, `Bewerken`, `Selecteren`, `Extra`, `Regio's`, `Beeld`, `Snap` en `Opnemen`. Klik met rechts op de golfvorm voor de meeste items van Edit.

| Item | Wat het doet |
|---|---|
| `Knippen`, `Kopiëren` | De selectie knippen of kopiëren |
| `Plakken als invoeging` | Voegt het klembord in bij de cursor |
| `Plakken als vervanging` | Vervangt de selectie door het klembord |
| `Plakken als mix` | Mengt het klembord door de audio |
| `Plakken met stretch` | Past het klembord aan de lengte van de selectie aan |
| `Delete` | Verwijdert de selectie |
| `Wissen (stilte)` | Maakt de selectie stil |
| `Trimmen (selectie behouden)` | Houdt alleen de selectie (`Ctrl+Del`, zoals in Edison) |
| `Stilte invoegen...` | Voegt stilte toe bij de cursor (`Ins`, zoals in Edison) |
| `Klikvrij (vloeiend) bewerken` | Knipt, verwijdert, trimt, plakt en maakt stil zonder klikken aan de randen |

Het menu heeft ook `Plakken mixen (envelope)`, `Plakken mixen (spectraal)...`, `Plakken en vervangen (drum)`, `Selectie naar een nieuw Sampler-kanaal sturen` en `Het deel na de loop verwijderen`.

## Hulpmiddelen en de werkbalk

Het menu `Extra` is gegroepeerd als `Envelope`, `Amp`, `Golfvorm`, `Tijd`, `Kanalen`, `Synthese`, `Scripts`, `Noise gating`, `Spectraal`, `Regio's` en `Analyse`. Het bevat onder meer `Amp...`, `Normaliseren`, `Fade-in`, `Fade-out`, `Fadecurve`, `Reverse`, `Time-stretch / pitch-shift...`, `Resamplen...`, `Opschonen (ruisonderdrukking)...`, `Equaliseren...`, `Convolutiereverb...` en `Omzetten naar MIDI`.

De werkbalk heeft knoppen voor de gangbare bewerkingen: `Knippen`, `Kopiëren`, `Plakken`, `Delete`, `Trimmen`, `Stilte`, `Fade-in`, `Fade-out`, de fadecurve, `Normaliseren`, `Amp...`, `Reverse`, `Inverteren`, `Midden`, `Stretch...`, `Resamplen...`, `Marker`, `Regio` en `Loop instellen`.

Een hulpmiddel met instellingen opent een eigen venster met `Reset`, `Voorbeluisteren`, `Accepteren` en `Annuleren`. `Accepteren` is één stap ongedaan maken.

## Ongedaan maken

De editor heeft een eigen lijst voor ongedaan maken, los van die van het project. `Ctrl+Z` maakt de stappen van de editor ongedaan en `Ctrl+Y` herstelt ze. De knop `Bewerkgeschiedenis` toont ze in een lijst.

Als je een editor sluit met bewerkingen die je niet hebt verstuurd, vraagt hij eerst: `Naar kanaal sturen` (of `Opslaan als...`), `Verwerpen` of `Annuleren`.

## Het resultaat versturen

De knop `Sturen` heeft:

| Item | Wat het doet |
|---|---|
| `Naar de Playlist sturen als audioclip` | Zet de audio op de Playlist |
| `Naar het geselecteerde kanaal sturen` | Geeft de audio aan het geselecteerde Sampler-kanaal |
| `Naar een nieuw Sampler-kanaal sturen` | Maakt een nieuw kanaal met de audio |
| `Selectie naar een nieuw Sampler-kanaal sturen` | Hetzelfde, maar alleen met de selectie |
| `Replace the sample of "..."` | Geeft de audio terug aan het kanaal waar die vandaan komt |

`Bestand › Opslaan als WAV` slaat het op als bestand van 16 bit, 24 bit of 32-bit float. Met de sleepknop sleep je de selectie, of de hele audio, naar de Playlist of de Channel Rack.

## Een bestand neerzetten

Zet een audiobestand uit de [Browser](/wiki/browser/) of je systeem op de editor. Terwijl je het boven de golfvorm houdt, krijgt de golfvorm een omlijning en staat erbij wat het neerzetten doet.

- Een lege editor opent het bestand.
- Boven audio vervangt het bestand die. Dit is één stap ongedaan maken, dus `Ctrl+Z` brengt de oude audio terug.
- Houd `Ctrl` ingedrukt tijdens het neerzetten om het bestand in plaats daarvan bij de cursor in te voegen.

## Toetsen

Deze werken zolang de editor focus heeft.

| Toets | Wat het doet |
|---|---|
| `Space` | Afspelen of stoppen |
| `R` | Opnemen |
| `Del` | De selectie verwijderen |
| `Ctrl+Del` | Trim: alleen de selectie houden |
| `Ins` | Stilte invoegen bij de cursor |
| `Ctrl+X` / `Ctrl+C` / `Ctrl+V` | Knippen, kopiëren, plakken |
| `Ctrl+Z` / `Ctrl+Y` | Ongedaan maken, opnieuw |
| `Ctrl+S` | Opslaan als WAV |
| `Home` / `End` | Cursor naar het begin of het einde |
| `M` | Een markering toevoegen bij de cursor |
| `L` | Het afspelen herhalen |
| `S` | Golfvorm of spectrogram |
| `E` | Wat de muis bewerkt: de golfvorm of een envelope |
| `C` | Klikvrij bewerken aan of uit |
| `F` | Helemaal uitzoomen |
| `+` / `-` | In- of uitzoomen |
| `1` tot `5` | Snapmodus |
| `F2` | Sample-eigenschappen |

## Zie ook

- [Opnemen](/wiki/recording/)
- [Kanaalinstellingen](/wiki/channel-settings/)
- [Playlist](/wiki/playlist/)
- [Undo history](/wiki/undo-history/)
