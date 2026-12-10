---
source: 6efa5a9d61
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
LYNX SHARE heeft geen telemetrie, geen analytics, geen reclame, geen account en geen licentiecontrole. Bijna alles blijft op je computer. Deze pagina somt de paar keren op dat het verbinding maakt, en hoe je ze allemaal stopt. Het volledige beleid staat in [PRIVACY.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/PRIVACY.md).

## Waarmee LYNX SHARE contact maakt

| Wat | Waar | Wanneer | Hoe je het uitzet |
|---|---|---|---|
| Updatecontrole | De openbare releaselijst van GitHub | Een paar seconden na de start, hooguit elke drie uur, en alleen als je het in de welkomstkaart aan liet staan | `Opties › Algemene instellingen...`, haal `Automatisch controleren op updates` weg |
| Updatedownload, `Go back to...` | De releases van het project op GitHub | Alleen als je klikt | Niet klikken |
| Crashrapport | `lynx-share.com` | Alleen als je op `Sturen` klikt, of `Altijd versturen` koos | `Opties › Algemene instellingen...`, `Crashrapporten`, `Nooit versturen` |
| Stem-model | Hugging Face | Eenmalig, alleen nadat je `Stems uit sample halen` kiest en met de download instemt. Je audio wordt niet geüpload | Niet instemmen |
| Live-sessie | `relay.lynx-share.com` | Alleen terwijl je in een live-sessie zit. Ze is end-to-end versleuteld en de relay kan haar niet lezen | De sessie verlaten |

Een pakket (`Project versturen...`, `Een deel samenvoegen...`) is een bestand en gebruikt geen netwerk. De optie `Afstandsbediening` luistert alleen op je eigen computer (`127.0.0.1`), en de pluginscan en de sandbox zijn lokaal.

Links in het menu `Help`, in het venster Support, in `Projectinfo` en de vertaallink openen alleen je webbrowser wanneer je erop klikt. De browser, niet LYNX SHARE, maakt dan de verbinding.

Plugins van derden zijn andere programma's. Ze kunnen op eigen houtje licenties controleren of presetwinkels openen, ook terwijl ze worden gescand. LYNX SHARE kan dat van binnenuit niet tegenhouden.

## Offline werken

Voor een computer zonder netwerk, of de sandbox van een packager, zet je de offlinemodus aan. Die blijft aan, wat de instellingen ook zeggen.

- Stel de omgevingsvariabele `LYNX_OFFLINE=1` in (`true`, `yes` en `aan` werken ook), of
- start het programma met `--offline`, bijvoorbeeld `LYNX.exe --offline`.

Dan opent LYNX SHARE zelf geen enkele netwerkverbinding:

- de updatecontrole draait niet, en `Bijwerken` en `Go back to...` zeggen dat het programma offline is;
- `Livesessie starten...` en `Deelnemen aan livesessie...` zijn grijs met een opmerking;
- een crashrapport wordt nooit verzonden. Het wacht in de instellingenmap en gaat later weg, als de modus uit staat en je akkoord gaat;
- het stem-model wordt niet gedownload. Is het al geïnstalleerd, dan werkt het als gewoonlijk. Om het offline te gebruiken, kopieer je het bestand naar de modellenmap.

`Project versturen...` en `Een deel samenvoegen...` werken nog steeds. De modus verandert geen enkele instelling: zonder de variabele gedraagt dezelfde installatie zich als voorheen. Er is geen schakelaar voor in de Instellingen. LYNX SHARE zet hem niet voor je aan of uit.

Ook zonder de modus start en werkt LYNX SHARE volledig zonder netwerk. Niets wacht bij het opstarten op het netwerk, en een mislukte updatecontrole is stil.

## Gerelateerd

- [Updates, kanalen en teruggaan](/wiki/updates/)
- [Online sessies](/wiki/online-sessions/)
- [Opdrachtregel](/wiki/command-line/)
- [Het project steunen](/wiki/support/)
