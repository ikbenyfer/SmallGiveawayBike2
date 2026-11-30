# STATE

**Laatst bijgewerkt:** 2026-11-30
**Fase:** development: mijlpaal 3 + 4 eerste versie uit (v0.0.4); volgende: mijlpaal 5 (wijk, bomen, props)

## Releases (privé repo, allemaal --latest=false)
- v0.0.1 renderer-basis · v0.0.2 PBR + Blender-gebouwen + SSR/TAA · v0.0.4 mensen + voertuigen met schade (v0.0.3 overgeslagen: samengevoegd)

## Werkwijze (gebruiker, 30-11)
- Niets meer vragen, zelfstandig doorbouwen ("maak echt alles"). Alleen één exe-check (wincheck) per release, niet na elke wijziging.
- Downloads van assets blijven verboden zonder expliciet ja.
- Alles van deel 1 moet terugkomen (winkels, wapens, ...) in veel betere kwaliteit; bomen en props moeten echt beter.

## Hoe het nu werkt (kort)
- Assets in CI: `tools/texgen/texgen.py` (24 PBR-materialen), Blender headless: `tools/blender/buildings.py`, `humans.py` (+ `sdf_head.py`), `vehicles.py`. Kleiweergaven (Cycles) als artefact `previews`.
- glTF spiegelt V (v -> 1 - v): shaders houden daar rekening mee (etalage-markering, zone-UV van mensen).
- Speciale materiaal-lagen in de shader: 999 raam, 998 lichaam, 997 oog, 970..987 voertuigmaterialen; instance-pattern 7 = mens, 8 = voertuig.
- Animatie: procedureel in modelruimte (`src/anim/anim.c`), los van botassen.

## Metingen v0.0.4 (Vega 7, 1080p)
LOW 57.3 fps (eis 60: net niet), HIGH 34.8 dag / 31.6 nacht, laden < 3.1 s.

## Stand 30-11 (na v0.0.4, nog niet uitgebracht)
- Auto's opnieuw gemodelleerd (echt profiel, ruiten in raamband, losse lampen); neus nog niet perfect (zwarte wiggen).
- Mijlpaal 5 (deels): Blender-bomen (eik/linde/den, wind, alpha-schaduw) en 13 props; geplaatst in de testscène (nog geen echte wijk/haven/park/brug).
- Mijlpaal 6: `src/game/traffic.c` (rijstroken, verkeerslichten met dezelfde klok als de shader, afslaan, voorrang, politie 1-3 sterren, ontsnappen buiten zicht); voetgangers schrikken/vallen om.
- Mijlpaal 7: `src/game/weather.c` + shaders (atmosfeer, wolken, maan/sterren, nat/plassen, regen, lensdruppels, bloom-keten, flare, motion blur, DOF, korrel, CA).
- Mijlpaal 8: `weapons.c` (4 eigen wapens), `gamestate.c` (geld, gezondheid, saveslots), `shops.c` (7 winkels met interieur, Mart-overval, Spray), HUD.
- CI cachet gegenereerde assets (hash van tools/texgen en tools/blender).

## Volgende stappen
1. CI-shots 35-43 controleren (weer, winkels, richten), fouten oplossen, release v0.0.8 met één wincheck.
2. Mijlpaal 9: 3 missies (koerier-tutorial, race, achtervolging) met cutscenes + Kokoro-stemmen, hoofdmenu met 3D-stad, pauze, SETTINGS (alle opties, toetsen vrij instellen, controller, loopstijl), kaart (M) + minimap, saveslots in het menu; geluid (motor per toerental, banden, stadsambient per tijd/weer, voetstappen per ondergrond) -> v0.1.0.
3. Daarna: echte wijk Old Giveaway (haven/park/brug, streaming), gezichten en auto-neus verfijnen, LOW >= 60 fps.
