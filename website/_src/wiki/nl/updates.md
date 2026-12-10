---
source: f1e2d4304c
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
LYNX SHARE wordt vaak bijgewerkt. Het kan je laten weten wanneer er een nieuwe versie is, die installeren, en de vorige terugzetten als de nieuwe je niet bevalt. Er is geen account en geen LYNX-server bij betrokken: de lijst met versies komt van de openbare releasepagina van het project op GitHub.

## Hoe de controle werkt

De eerste keer dat je LYNX SHARE start, toont de welkomstkaart `Automatisch controleren op updates`, aangevinkt. Er wordt niets gevraagd voordat je de kaart hebt beantwoord. Daarna leest LYNX SHARE een paar seconden na elke start de lijst met releases en vergelijkt het nieuwste nummer met zijn eigen nummer. De lijst wordt drie uur bewaard, dus de controle vraagt in die tijd hooguit één keer.

Als er een nieuwere versie bestaat, zegt een balk onder de werkbalk `LYNX SHARE <version> is beschikbaar`. Hij heeft `Wat is er nieuw`, een knop `Bijwerken` (of `Downloaden...`, zie hieronder) en een sluitknop die die versie overslaat. `Help › Nieuw in deze versie...` opent de releasenotities op de website.

Om de automatische controle uit te zetten, open je `Opties › Algemene instellingen...` en haal je `Automatisch controleren op updates` weg in het onderdeel `Updates`. `Nu controleren` daar en `Help › Controleren op updates...` vragen op elk moment. Mislukt een controle, dan meldt alleen een handmatige controle het; de automatische blijft stil.

## Kanalen

Er is geen kanaal om te kiezen. LYNX SHARE biedt altijd de nieuwste release aan met een hoger versienummer dan het jouwe, en de fase in de naam (`alpha`, `beta`) beslist niets. Een build en zijn eigen release hebben dezelfde versie, dus 0.1.34 krijgt 0.1.34-beta niet aangeboden.

## Wat `Bijwerken` doet

| Jouw build | Wat er gebeurt |
|---|---|
| Windows-installatieprogramma | Downloadt het nieuwe installatieprogramma, vraagt je project op te slaan, installeert het en start opnieuw |
| Windows-portable-zip, macOS | Downloadt het nieuwe bestand naar je map Downloads en toont het |
| Linux AppImage | Werkt het AppImage-bestand ter plekke bij en downloadt, wanneer het kan, alleen wat is veranderd |
| Linux `.tar.gz` | `Downloaden...` opent de releasepagina in je browser |
| Microsoft Store | De Store werkt het bij. Deze build heeft geen controle en geen updatebalk |

Elke download wordt gecontroleerd aan de hand van de `SHA256SUMS.txt` van zijn release voordat hij wordt gebruikt. Een beschadigd bestand wordt geweigerd. Na een AppImage-update biedt de balk `Oude kopie verwijderen...` aan en vraagt eerst om bevestiging.

## Terug naar de vorige versie

`Help › Terug naar <version>...` (ook `Opties › Algemene instellingen...`, `Updates`) installeert de versie die je vóór de laatste update had. Kent LYNX SHARE die niet, dan staat er `Terug naar de vorige versie...` en kiest het de nieuwste release die ouder is dan de jouwe.

1. Kies het item. LYNX SHARE zegt welke versie het gaat installeren.
2. Klik op `Terug`. Je project wordt eerst opgeslagen en na de herstart weer geopend.
3. De oudere versie start. De automatische controle biedt de versie die je verliet niet meteen weer aan. `Help › Controleren op updates...` doet dat wel.

Projecten die met de nieuwere versie zijn opgeslagen, openen nog steeds in de oudere. LYNX SHARE laat je weten wanneer een project van een nieuwere versie komt. Als er iets in staat dat daar niet bekend is, gebruik dan `Bestand › Een kopie opslaan voor een oudere LYNX...` voordat je teruggaat (zie [Opslaan, versies en back-ups](/learn/save-backups/)).

## Offline

Met `LYNX_OFFLINE=1` of de optie `--offline` wordt niets gecontroleerd of gedownload. Zie [Privacy en offlinemodus](/wiki/privacy-offline/).

## Gerelateerd

- [Installeren en bijwerken](/wiki/install/)
- [Privacy en offlinemodus](/wiki/privacy-offline/)
- [Updates](/updates/)
- [Probleemoplossing](/wiki/troubleshooting/)
