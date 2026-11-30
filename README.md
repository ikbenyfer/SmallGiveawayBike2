<p align="center"><img src="assets/logo_ii.png" width="640" alt="Small Giveaway Bike II"></p>

# Small Giveaway Bike II

Het vervolg op Small Giveaway Bike 1: een eigen open-wereldgame in **Big Giveaway City**, een donkere, natte havenstad. Fietsen, motoren en auto's zijn het hart van het spel. Het doel voor de pc-versie is het technische niveau en de sfeer van GTA IV (2008), met een volledig eigen stad, eigen personages, voertuigen en verhaal.

- **Taal en engine:** C11 met een eigen engine, OpenGL 3.3 core en SDL2. Geen Unity of Unreal.
- **Bouwen:** alleen via GitHub Actions (MinGW-w64 op Ubuntu). Lokaal hoeft niets geïnstalleerd te worden.
- **Platform nu:** Windows x64. Andere platforms komen na v0.1.0.

## Status: v0.0.1 (mijlpaal 1 van 8, renderer-basis)

Dit is **nog geen spel**. Het is een testscène die laat zien dat de nieuwe renderer werkt.

### Wat er al is
- Deferred renderer met G-buffer (albedo + AO, normaal, ruwheid/metaal, emissie, diepte)
- HDR (RGBA16F), automatische belichting (eye adaptation), ACES-tonemapping, kleurgrading via een 3D-LUT (licht ontkleurd, warm)
- Zonschaduw in 2–4 cascades met zachte randen (PCF, en PCSS vanaf HIGH)
- SSAO op halve resolutie met bilaterale blur (geen ruis, geen halo)
- Honderden puntlichten tegelijk (de testscène heeft er ongeveer 160)
- Dag, schemer en nacht met vloeiende overgangen; 's nachts gaan ramen, lantaarns en neon aan
- Eenvoudige lucht en hoogte- en afstandsmist
- Kwaliteit LOW, MEDIUM, HIGH, ULTRA en ULTRA+ (F5)
- F3-overlay: fps, frametijd, draw calls, driehoeken, RAM en videogeheugen
- Laden op achtergrondthreads; het venster blijft altijd reageren

### Wat nog komt (zie `docs/plan-v0.1.0.md`)
2. PBR-textures (procedureel) en de eerste echte gebouwen, SSR, TAA
3. De wijk Old Giveaway (Freebie Heights, Raffle Row, Prize Docks, Bonus Park, Jackpot Bridge), bomen en straatmeubilair
4. Mensen met skelet, huid, haar, kleding en animaties
5. Voertuigen met interieur en schade
6. Verkeer, voetgangers en politie
7. Weer (regen, mist), volledige dag/nacht, atmosfeer, volumetrisch licht en de rest van de nabewerking
8. Drie missies, menu's en geluid → daarna **v0.1.0**

### Eerlijk
- Alles in de testscène is nog placeholder-geometrie (dozen, bollen, cilinders) met eenvoudige patronen in de shader. Het ziet er nog niet uit als GTA IV. Deze mijlpaal gaat over licht en schaduw, niet over modellen.
- Gemeten prestaties staan in de release-notes. De testscène is veel lichter dan de echte stad wordt.

## Spelen
Download `SmallGiveawayBike2-Windows.zip` uit de nieuwste release, pak hem uit en start `SmallGiveawayBike2.exe`. De besturing staat in `LEESMIJ.txt`.

## Ontwikkelen
Zie `AGENTS.md` (werkwijze), `docs/` (plan, gameplan, techniek, mijlpalen) en `CREDITS.md` (libraries en licenties).
