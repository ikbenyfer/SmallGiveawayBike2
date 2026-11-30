# STATE

**Laatst bijgewerkt:** 2026-11-30
**Fase:** development: mijlpaal 02 (PBR en echte gebouwen) loopt nog

## Laatste actie
- v0.0.1 uitgebracht (renderer-basis).
- Plan herzien: 2 textures, 3 mensen, 4 voertuigen + crash, 5 wijk/bomen/props, 6 verkeer, 7 weer/post, 8 wapens + winkels, 9 missies.
- ADR 0002: modellen worden in CI met Blender 4.2 (headless) gemaakt.
- Mijlpaal 2, eerste deel klaar: texgen (19 materialen), 12 Blender-gebouwen met LODs, texture arrays, normal mapping, nep-kamers.
- Wincheck: HIGH 1080p 32 fps (krap), LOW 71 fps.

## Volgende stap
1. Prestaties: schaduwcascades 2-3 om en om verversen, culling per cascade, statische props in LOD-batches.
2. SSR + reflection probes, TAA + FXAA, etalages met winkelinterieur.
3. Wincheck en release v0.0.2.
Open: toestemming vragen voor een CC0-mensbasismodel (MakeHuman) vóór mijlpaal 3.
