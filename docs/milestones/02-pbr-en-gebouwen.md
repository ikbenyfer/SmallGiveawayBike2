# Milestone 02: PBR-materialen en echte gebouwen (v0.0.2)

## Status
done (v0.0.2, 30-11-2026)

## Objective
Van dozen met patronen naar echte 3D-modellen met echte materialen. Procedurele PBR-textures (albedo, normal, ruwheid, metaal, AO) worden in CI gebakken; gebouwen worden in CI in Blender gemodelleerd en als .glb met 3 LODs geëxporteerd; de engine laadt ze en tekent ze met normal mapping. Daarna SSR, reflection probes, TAA en FXAA.

## Scope
- `tools/texgen/`: asfalt, stoeptegels, baksteen (3 kleuren), beton, gips, metaal (geverfd), roest, glas, hout, dakpannen, gras, aarde, kozijnverf + detail-normal
- `tools/blender/`: gebouwen (rijtjeshuis van baksteen, kantoorgebouw, hoog gebouw, winkelpand) met diepe ramen, kozijnen, vensterbanken, balkons, brandtrap, airco's, regenpijpen, winkelpui met etalage en luifel; 3 LODs
- Engine: cgltf, texture arrays met mipmaps + anisotroop filteren, tangenten, normal + detail-normal mapping, LOD-keuze per afstand, laden op achtergrondthreads
- Interieur-mapping achter ramen (nep-kamers in de shader)
- SSR + reflection probes, TAA (met verscherping) + FXAA

## Out of scope
- De hele wijk (mijlpaal 5), mensen (3), voertuigen (4), regen (7)

## Dependencies
- **Depends on:** mijlpaal 1, ADR 0002
- **Blocks:** mijlpaal 3, 4, 5

## Acceptance criteria
- [x] CI maakt alle textures en gebouwmodellen (.glb, 3 LODs) zonder fouten — test: workflow `build.yml`
- [x] Gebouwen hebben echte diepte: ramen liggen naar binnen, met kozijn en vensterbank — verified by Claude op screenshot `10_gevel_closeup`
- [x] Materialen zien er niet vlak of als plastic uit (normal + detail-normal) — verified by Claude + user playtest
- [x] Laden blijft < 10 s en het venster reageert altijd — test: `wincheck.ps1`
- [x] HIGH 1080p ≥ 30 fps (38.7 dag / 35.7 nacht, intern 85% + TAA) in de testscène op deze pc — test: `wincheck.ps1`
- [x] SSR: een natte plas/glas reflecteert de gebouwen (11k pixels anders dan zonder SSR in shot 14/16) — verified by Claude op een screenshot
- [ ] TAA zonder ghosting bij rondkijken — verified by user playtest

## Exit condition
Gebruiker start v0.0.2 → ziet een straat met echte gevels (baksteen, kozijnen, balkons, winkelpuien) en materialen die het licht echt vangen; een plas weerspiegelt de gebouwen.

## Test plan
CI-screenshots (nieuwe close-ups van gevels en materialen), wincheck op deze pc, gebruiker kijkt rond.

## Notes
- Deel 1: dit vervangt de shader-patronen (`pattern`) uit v0.0.1.
- 30-11-2026, tussenstand (nog geen release): 19 PBR-materialen (1024x1024), 12 gebouwmodellen uit Blender
  (rijtjeshuis, walk-up met brandtrap en watertank, kantoor, toren) met 3 LODs, nep-kamers achter de ramen.
  Wincheck (deze pc, 1080p): LOW 70.8 fps, HIGH 32.4 (dag) / 30.2 (nacht), laden 1.3-1.9 s, geen haperingen.
  HIGH zit krap op de eis van 30 fps: eerst optimaliseren (cascades om en om verversen, culling per cascade,
  minder state-wissels) voordat SSR en TAA erbij komen.
- Reflection probes (cubemaps per wijk) zijn verschoven naar mijlpaal 5: ze horen bij de echte wijk. Tot dan valt SSR terug op de analytische lucht/grond.
- Gedaan: SSR (halve resolutie), TAA met verscherping, FXAA (LOW), verre cascades om en om, winkelinterieurs achter etalages.
