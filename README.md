<p align="center"><img src="assets/logo_ii.png" width="640" alt="Small Giveaway Bike II"></p>

# Small Giveaway Bike II

Het vervolg op Small Giveaway Bike 1: een eigen open-wereldgame in **Big Giveaway City**, een donkere, natte havenstad. Fietsen, motoren en auto's zijn het hart van het spel. Het doel voor de pc-versie is het technische niveau en de sfeer van GTA IV (2008), met een volledig eigen stad, eigen personages, voertuigen en verhaal.

- **Taal en engine:** C11 met een eigen engine, OpenGL 3.3 core en SDL2. Geen Unity of Unreal.
- **Bouwen:** alleen via GitHub Actions (MinGW-w64 op Ubuntu). Lokaal hoeft niets geïnstalleerd te worden.
- **Platform nu:** Windows x64. Andere platforms komen na v0.1.0.

## Status: v0.1.0 (eerste speelbare versie)

Een eerste speelbare versie: één stuk van de stad met drie missies. Nog geen volledig spel.

### Wat er is
- **Renderer:** deferred met HDR, automatische belichting, ACES, kleurgrading, zonschaduw in cascades (PCSS), SSAO, SSR, TAA, bloom, lens flare, bewegingsonscherpte, scherptediepte, korrel, regendruppels op de lens, fysieke lucht met wolken, maan en sterren, natte straten met plassen
- **Stad:** gebouwen, winkels met interieur, bomen, lantaarns, verkeerslichten en straatmeubilair (alle modellen in Blender gemaakt via scripts in CI)
- **Mensen:** speler en 60 voetgangers met skelet, gezicht, haar, kleding, 9 loopstijlen, vluchten en omvallen
- **Voertuigen:** fietsen, motoren en auto's met interieur, lichten, schade (deuken, loshangende en losvallende delen, rook en vuur)
- **Verkeer en politie:** rijstroken, verkeerslichten, afslaan en voorrang; politie met 1–3 sterren
- **Weer en tijd:** zon, bewolkt, mist en regen; doorlopende dag en nacht
- **Wapens en winkels:** 4 eigen wapens (Hollis P9, Vektor 45, Ranger AR, Brakk 12); alle winkels uit deel 1: Block Arms, Giveaway Burger, Drip, Bling, Block Gym, Giveaway Mart (overval), Block Spray, Giveaway Bank (kluis), Giveaway Auto (dealer), Bike Shop, Block Customs (motor opvoeren) en je eigen huis
- **REAL NL:** rijd door het echte Nederland: kies in het hoofdmenu REAL NL en een startpunt in Heemskerk/Beverwijk (ingebouwd, ook offline) of typ een postcode (laadt van internet: 3D BAG en PDOK). Echte gebouwen met hun hoogte, straatnamen, water en groen; de kaart laadt in tegels terwijl je rijdt.
- **Verhaal:** 8 missies tegen Vince Jackpot (koerier, race, achtervolging, geldtransport, posters, geldwagen, schietpartij, finale) met cutscenes, ingesproken stemmen en een slotscène
- **Menu's:** hoofdmenu, pauze, instellingen (grafisch, geluid, toetsen), kaart en minikaart, opslaan en laden, controller
- **Geluid:** eigen mixer met motor per toerental, banden, schoten, inslagen, sirenes, voetstappen en omgeving

### Wat nog komt
- De rest van Old Giveaway (haven, park, brug) en het streamen van een grotere stad
- Fijnere gezichten, betere neus en interieur van de auto's, ragdolls, meer animaties
- Reflectieprobes, LOW op minstens 60 fps op een iGPU

### Eerlijk
- Het ziet er beter uit dan deel 1, maar het is geen GTA IV en zeker niet fotorealistisch. Gezichten en sommige auto-onderdelen zijn nog grof.
- De stemmen zijn gemaakt met Kokoro (lokaal) en zijn Engels, want Kokoro spreekt geen Nederlands. De ondertitels zijn Nederlands.
- Gemeten prestaties staan in de release-notes.

## Spelen
- **Windows, met launcher (aanbevolen):** download de repo (of alleen `tools/launcher`) en start
  `powershell -ExecutionPolicy Bypass -File tools\launcher\install_launcher.ps1`. Daarna staat **Small Giveaway Bike**
  op je bureaublad: de launcher installeert deel 1 en deel 2 en werkt ze vanzelf bij.
- **Windows, los:** download `SmallGiveawayBike2-Windows.zip` uit de nieuwste release, pak hem uit en start `SmallGiveawayBike2.exe`.
- **Steam Deck:** download `SmallGiveawayBike2-SteamDeck.tar.gz`, pak hem uit in de bureaubladmodus en dubbelklik op
  "Installeer op Steam Deck". Het spel komt dan in je Steam-bibliotheek. Zie `LEESMIJ-SteamDeck.txt`.

Besturing staat in `LEESMIJ.txt`.

## Ontwikkelen
Zie `AGENTS.md` (werkwijze), `docs/` (plan, gameplan, techniek, mijlpalen) en `CREDITS.md` (libraries en licenties).

## Licentie en ondertekening
- Code: MIT (zie `LICENSE`).
- Code signing policy: zie [`docs/code-signing-policy.md`](docs/code-signing-policy.md). Free code signing provided by SignPath.io, certificate by SignPath Foundation (zodra de aanvraag is goedgekeurd; zie `docs/signpath-aanvraag.md`).
