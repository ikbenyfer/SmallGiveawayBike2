# Milestone 03: Mensen (v0.0.3)

## Status
eerste versie in v0.0.4 (30-11-2026); gezichten en kapsels moeten nog beter

## Objective
Mensen die er als mensen uitzien (GTA IV-niveau als doel), als één doorlopend geskind lichaam met skelet, plus de speler met third- en first-person-camera en voetgangers op de stoep.

## Scope
- `tools/blender/humans.py`: 12 lichaamstypes (man/vrouw x slank/gemiddeld/zwaar x 2 lengtes), lichaam via Skin-modifier + subdivision, hoofd en nek als SDF (2 mm, surface nets, `tools/blender/sdf_head.py`) en via boolean samengevoegd; oogbollen; 53 botten (ook vingers); automatische gewichten; 3 LODs (24k / 6k / 1,5k driehoeken); 10 kapsels (haarkap + kaarten met alpha)
- Textures: huid (poriën), haar (lokken met alpha), katoen, denim, leer
- Engine: geskinde meshes, bot-matrices in een texture (veel personages per draw call), kledingzones in de shader (shirt: tanktop/T-shirt/lange mouw; broek: kort/jeans/pantalon; schoenen), huidtint, oogkleur (iris, pupil, glans), wenkbrauwen, lippen, stoppels, afgezwakte SSS op de huid
- Animatie (procedureel, in modelruimte): stilstaan (ademen), lopen, rennen, sprinten, springen, vallen; 9 loopstijlen uit deel 1 (G)
- Speler: WASD, Shift rennen, Shift+Ctrl sprint, spatie springen, botsen met gebouwen, third person (muis) en first person (V); Tab = vrije camera
- 60 voetgangers op de stoepen, elk met eigen lichaam, kapsel, kleding en loopstijl

## Out of scope (later)
- Gebakken normal maps uit hoog detail, hair cards met eigen schaduw-alpha, ragdoll en inverse kinematics (voeten, handen aan het stuur), in- en uitstappen (mijlpaal 4), telefoneren/praten/zitten/zwaaien/schieten/duiken (mijlpaal 8)

## Dependencies
- **Depends on:** mijlpaal 2
- **Blocks:** mijlpaal 4 (instappen), 6 (voetgangers-AI), 8 (missies)

## Acceptance criteria
- [ ] CI bouwt 12 mensen met skelet en gewichten — test: assets-job (log `human_*`)
- [ ] Close-up van een gezicht met ogen, wenkbrauwen, neus, lippen en oren — verified by Claude op shot `19_gezicht`
- [ ] Mensen lopen met bewegende armen en benen (geen A-houding) — verified by Claude op shots 21/24
- [ ] Speler bestuurbaar met third/first person — verified by user playtest
- [ ] HIGH 1080p ≥ 30 fps met 60 voetgangers — test: wincheck

## Exit condition
Gebruiker start v0.0.3 → loopt als speler door de straat tussen voetgangers; elk ziet er anders uit; met V kijkt hij door zijn eigen ogen.

## Notes
- Eerste poging (hoofd = bol met bultjes) leverde een etalagepop op; vervangen door een SDF-hoofd zoals in deel 1, maar fijner (2 mm).
- Botassen uit de glTF-export zijn onzeker; de animatie draait daarom in modelruimte (los van de botassen).
