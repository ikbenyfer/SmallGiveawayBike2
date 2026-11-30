# ADR 0002: Echte 3D-modellen met Blender (headless, in CI)

## Status
accepted

## Date
2026-11-30

## Context
De gebruiker wil dat de game "niet alleen uit code" bestaat, maar echte 3D-modellen heeft: gebouwen, props, bomen, mensen en auto's op GTA IV-niveau. Met alleen primitieve vormen en patronen in de shader (v0.0.1) lukt dat niet. Een eigen modelleerprogramma in C schrijven (afschuinen, booleans, vereenvoudigen, maps bakken) kost veel tijd en wordt nooit zo goed als een echte 3D-tool. Er mag lokaal niets geïnstalleerd worden, en er mogen geen modellen gedownload worden zonder toestemming.

## Decision
Alle modellen worden in GitHub Actions gemaakt met **Blender (officiële release 4.2 LTS, GPL, alleen als bouwgereedschap)** in headless-modus (`blender -b -P script.py`). Onze eigen Python-scripts in `tools/blender/` bouwen de modellen (bmesh, modifiers zoals bevel, solidify, decimate) en exporteren ze als `.glb` met 3 LODs naar `data/models/`. Textures blijven eigen procedurele generators (`tools/texgen/`). Blender wordt niet meegeleverd en de modellen zijn volledig van ons. De engine laadt de `.glb` met cgltf.

## Consequences
### Positive
- Echte modellen met echte geometrie: ramen die naar binnen liggen, afgeschuinde randen, kozijnen, balkons.
- Vereenvoudigen voor LODs (decimate) en later normal maps bakken (Cycles) zonder eigen code.
- Dezelfde aanpak werkt later voor props, bomen, auto's en mensen.

### Negative
- CI-tijd: Blender ophalen (~350 MB, gecachet) en modellen bouwen kost een paar minuten per build.
- Ik zie de modellen alleen via screenshots, niet in een editor.

## Alternatives considered
- **Alles in C (SDF + surface nets):** blijft gebruikt voor organische vormen (mensen), maar is te beperkt voor harde vormen en LODs.
- **Downloaden van kant-en-klare modellen:** alleen na toestemming van de gebruiker, en dan alleen CC0.
- **Blender uit Ubuntu (apt):** onzeker of de glTF-exporter erin zit; de officiële release heeft alles.

## Related
- ADR 0001, `docs/milestones/02-pbr-en-gebouwen.md`
