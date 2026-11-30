# STATE

**Laatst bijgewerkt:** 2026-11-30
**Fase:** development: v0.2.0 uit (latest, repo OPENBAAR sinds 30-11 op verzoek van de gebruiker)

## Releases (repo openbaar sinds 30-11)
- v0.0.1 renderer-basis · v0.0.2 PBR + Blender-gebouwen + SSR/TAA · v0.0.4 mensen + voertuigen met schade (v0.0.3 overgeslagen: samengevoegd) · v0.1.0 (latest): wijk-props, verkeer, weer, wapens, winkels, 3 missies met Kokoro-stemmen, menu's, geluid (v0.0.5-v0.0.8 samengevoegd)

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
1. Prestaties: v0.1.0 gemeten LOW 49.1 fps, HIGH 28.6 dag / 26.8 nacht, laden 1.7-4.6 s (eis LOW 60: niet gehaald). Verder: schaduwcascades op LOW beperken, gebouw-LOD in de schaduw, minder lichten op LOW.
2. Echte wijk Old Giveaway (haven, park, brug, streaming), reflectieprobes.
3. Gezichten en auto-neus (zwarte wiggen) verfijnen, auto-interieur, ragdolls, meer animaties.

## Stand 30-11 avond (v0.2.0)
- Grotere stad: `src/game/roads.c` (wegennet), ring + wijken in `testscene.c`; verkeer over het hele net.
- Steam Deck: CI-job `steamdeck` (ubuntu-22.04), `tools/steamdeck/` (installer + shortcuts.vdf).
- Launcher deel 1 + 2: `tools/launcher/` (installeert naar %LOCALAPPDATA%\SmallGiveawayBikeLauncher).
- Gemeten v0.2.0: LOW 42.1, HIGH 25.7 dag / 23.8 nacht. Prestaties moeten omhoog (eis LOW 60).
- Nog: voetgangers in de nieuwe wijken, missies in de nieuwe wijken, brug, Steam Deck echt testen.

## Stand 30-11 nacht (v0.3.0)
- REAL NL (`src/nl/`): data-code uit deel 1 (json, tegelformaat, 3D BAG/PDOK), nieuw: streaming-thread, bouwen met
  materialen (baksteen naar bouwjaar, ramen 999), botsing (nl_blocked via testscene_blocked bij x > 10000), kaarten.
  Wereld ligt rond (20000, 20000). Missies uit in REAL NL. Pakket `assets/nl_hb.pak` (2 MB) uit deel 1.
- TAA/motion blur: vlag in G-buffer RT2.b (1 = bewegend: mens/voertuig).
- Gemeten v0.3.0: LOW 44.3, HIGH 25.2 dag / 22.9 nacht (in de stad).
- Nog: REAL NL echte dakvlakken (LoD 2.2), voetgangers/verkeer in REAL NL, prestaties.
