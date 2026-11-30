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

## Volgende stappen
1. Mijlpaal 5: de wijk Old Giveaway (Freebie Heights, Raffle Row, Prize Docks met water, Bonus Park, Jackpot Bridge), bomen (Blender: stam/takken/bladkaarten in de wind), gras, straatmeubilair in hoge kwaliteit, reflection probes, streaming per vak.
2. Daarna 6 verkeer/voetgangers-AI/politie, 7 weer/dag-nacht/post, 8 wapens + winkels, 9 missies/menu's/geluid -> v0.1.0.
3. Tussendoor: gezichten verfijnen (kaak/wangen gladder, oogleden), auto-interieur minder blokkerig, LOW weer >= 60 fps.
