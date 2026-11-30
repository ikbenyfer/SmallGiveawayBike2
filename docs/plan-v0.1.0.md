# Plan v0.1.0 — Small Giveaway Bike II (Windows)

Status: **goedgekeurd** op 30-11-2026 ("ja begin maar"). Stad: **Big Giveaway City** (zie `gameplan.md`).

## 1. Uitgangspunten

| Wat | Keuze |
|---|---|
| Map | `Downloads\max 5gb\Small Giveaway Bike II` (deze map) |
| Repo | `ikbenyfer/SmallGiveawayBike2`, **privé**; openbaar alleen na jouw ja |
| Taal / engine | C11, eigen engine, OpenGL 3.3 core (4.x-extra's alleen als de kaart het kan) |
| Libraries (CI haalt ze op) | SDL2 (zlib), cgltf (MIT), stb_image + stb_image_write (public domain), dr_mp3 (public domain / MIT-0) voor de Kokoro-stemmen, glad-loader (gegenereerd, MIT/public domain). Alles in `CREDITS.md`. |
| Bouwen | Alleen GitHub Actions: MinGW-w64 op Ubuntu, met de robuuste apt-mirrorstap uit deel 1 |
| Assets | Textures en modellen worden in CI gemaakt door eigen generators in C, gebakken naar `.png` / `.glb` (3 LODs). Niets downloaden zonder jouw ja. |
| Testpc (gemeten) | AMD Ryzen 5 PRO 5650U met Radeon Vega 7 (iGPU, 512 MB vast + gedeeld), 15 GB RAM, 1920×1080 |

### Wat ik uit deel 1 overneem (als kopie, deel 1 blijft onaangeroerd)

| Uit deel 1 | Wordt in deel 2 |
|---|---|
| `Game/human.c`, `Game/pro_models.c` (SDF-bouwstenen + surface nets) | `tools/modelgen/sdf.c` + `surfnets.c`, uitgebreid met skin-gewichten, UV's, QEM-vereenvoudiging en normal-map-bakken |
| `Render/pro_post.h` (SSAO, bloom, godrays, FXAA) | Alleen als ideeënbron: alles wordt herschreven voor GL 3.3 + HDR (de oude versie werkt op RGBA8 en GLES2) |
| `Game/phys.c` (vering, grip, driften) | Basis voor `src/vehicle/drive.c` (arcade-model met gewicht en overhelling) |
| Missie-opzet uit `game.c` (checkpoints, stappen, intro/pass/fail) | `src/mission/` met data-gedreven missies |
| `tools/make_voices.py` (Kokoro) | `tools/voices/make_voices.py`, zelfde aanpak, nieuwe sprekers |
| `.github/workflows/build.yml` (Windows-job + apt-mirrors) | `.github/workflows/build.yml` |
| `assets/logo_source.jpg` (logo) | `assets/logo_ii.png`: zelfde logo met **BIKE II** (al gemaakt met `tools/make_logo_ii.py`, de echte letter I uit BIKE twee keer gekopieerd). Wordt het exe-icoon, het laadscherm, het hoofdmenu en de README-kop. |

## 2. Eerlijke verwachting t.o.v. GTA IV

Ik zeg dit vooraf, zodat je niet aan het eind verrast wordt:

- **Licht, lucht, regen en mist** kunnen technisch op of boven GTA IV uitkomen: GTA IV had geen SSR, geen fysieke lucht en geen TAA. Hier is de kans het grootst.
- **Gebouwen, straten, auto's**: met procedurele PBR-textures en diepe gevels kan het in de buurt komen. De zwakte is variatie: een kunstenaarsteam maakt honderden unieke gevels, ik maak er een paar generators met parameters.
- **Mensen en gezichten** zijn het grootste risico. GTA IV had door mensen geboetseerde gezichten met foto-textures en motion capture. Mijn mensen komen uit code (SDF) en animaties uit code (procedurele keyframes, geen motion capture). Verwachting: duidelijk beter dan deel 1, geloofwaardig op loopafstand, maar in een close-up zichtbaar "game-achtig". Ik ga ze **niet** fotorealistisch noemen.
- **Ragdoll**: ik bouw een actieve ragdoll (armen gaan beschermend uit, lichaam rolt door). Dat lijkt op het Euphoria-gevoel, maar is veel eenvoudiger dan Euphoria zelf.
- **Prestaties op deze pc**: een Vega 7 is ongeveer een kwart van een GTX 1060. HIGH 1080p ≥ 30 fps met deferred + 4 cascades + SSAO + SSR + volumetrisch licht + TAA is haalbaar, maar alleen met een strak budget (effecten op halve resolutie, verre cascades niet elk frame verversen, instancing). Haal ik het niet, dan zeg ik dat met de gemeten cijfers, en stel ik een oplossing voor (bijv. HIGH op 85% resolutie met TAA-upscaling). Ik verander de eis niet stilletjes.
- **GTX 1060 / ULTRA 60 fps** kan ik **niet meten**: zo'n kaart heb ik niet. Ik schat het alleen in.
- **Scope**: dit is veel. Alles uit 2.3 (12 auto's, 30 kledingstukken, alle animaties) hoort bij de hele game; v0.1.0 krijgt wat in sectie 3 van je prompt staat. Wat niet in v0.1.0 past, komt in `docs/backlog.md`.

## 3. Bestandsstructuur

```
Small Giveaway Bike II/
├─ .github/workflows/build.yml     CI: tools → assets → exe → zip → screenshots → release
├─ src/
│  ├─ core/        geheugen, threads + jobsysteem, wiskunde, log, bestanden, config
│  ├─ platform/    SDL2: venster, GL-context, invoer (toetsenbord/muis/controller), audio-device
│  ├─ render/      gl-laag, gbuffer, lights (clustered), shadows (CSM + spot), ssao, ssr,
│  │               probes, sky, clouds, fog, volumetric, post (bloom/flare/mblur/dof/grain/ca),
│  │               taa, fxaa, tonemap+lut, decals, particles, rain, overlay (F3), ui
│  ├─ assets/      glb-lader (cgltf), textures (stb_image), streaming per vak op achtergrondthreads
│  ├─ world/       stadsvakken, wegen-graaf, verkeerslichten, kade/water, park, brug
│  ├─ anim/        skelet, clips, blending, loopstijlen, IK (voeten/handen), ragdoll
│  ├─ vehicle/     rijmodel (arcade), fiets/motor, schade (deuken, ruiten, losse delen), lichten
│  ├─ ai/          verkeer, voetgangers, politie (sterren, zicht, achtervolging)
│  ├─ mission/     missies, checkpoints, cutscenes, ondertitels
│  ├─ audio/       eigen mixer: motor per toerental, banden, ambient, voetstappen, stemmen
│  ├─ game/        speler, camera (3e persoon + first person), menu's, kaart/minimap, saves
│  └─ main.c
├─ shaders/       .glsl-bestanden (gaan naast de exe mee in de zip)
├─ tools/
│  ├─ texgen/      procedurele PBR-textures (C) → data/textures/*.png
│  ├─ modelgen/    SDF + surface nets + QEM + normal-bake + skinning → data/models/*.glb
│  ├─ citygen/     de wijk (600×600 m) in vakken → data/city/*.bin
│  ├─ voices/      Kokoro-pipeline (draait lokaal op deze pc, uitkomst wordt gecommit)
│  └─ wincheck/    PowerShell: exe starten met --appdata, Process.Responding, laadtijd, fps
├─ assets/       logo_ii.png (+ bron uit deel 1)
├─ data/           (alleen in CI gevuld, niet in git, behalve stemmen)
├─ docs/           gameplan, tech, ADR's, mijlpalen, backlog, STATE
├─ AGENTS.md, CLAUDE.md, README.md, CREDITS.md, VERSION
```

Screenshots in CI: dezelfde engine wordt in CI ook voor Linux gebouwd (alleen als testprogramma, niet als release) en draait onder Xvfb met Mesa llvmpipe (OpenGL 4.5 in software). Dat geeft vaste camerastandpunten, zoals de SGB PROSHOTS-reeks. Langzaam, maar het werkt zonder GPU. De echte prestatiemeting gebeurt altijd op deze pc met de Windows-exe.

## 4. Mijlpalen

Schatting in werksessies (één sessie = één lange zit van mij met build + controle). Grove schatting, kan 50% uitlopen.

| # | Release | Inhoud | Klaar als (jij ziet…) | Schatting |
|---|---|---|---|---|
| 1 | v0.0.1 | Repo + CI + venster, GL 3.3, jobsysteem, **deferred G-buffer, HDR, eye adaptation, ACES + LUT, CSM 4 cascades (PCF/PCSS), SSAO half-res + bilaterale blur**, F3-overlay, exe-check-script, testscène (vloer, blokken, bollen van verschillende materialen, 200 puntlichten) | Testscène start < 10 s, schaduwen zacht, geen AO-halo, F3 toont fps/draw calls/driehoeken/geheugen | 3–4 |
| 2 | v0.0.2 | Texture-generators (asfalt, stoeptegels, baksteen, beton, gips, metaal, roest, glas, hout, dakpannen, gras, aarde, stof, huid, haar) + detail-normals, glb-pijplijn met 3 LODs, **eerste gebouwen** (diepe ramen, kozijnen, balkons, brandtrappen, interieur-mapping), SSR + reflection probes, TAA + FXAA | Een straat met 4–6 gebouwen in ochtendlicht; natte plas reflecteert | 3–4 |
| 3 | v0.0.3 | De wijk 600×600 m in vakken (centrum, bakstenen woonwijk, kade + haventje, park, brug), straatmeubilair, bomen met alpha-bladeren in de wind, gras/onkruid, decals, streaming, kwaliteitsniveaus LOW…ULTRA+ | Vrij rondvliegen door de hele wijk, geen haperingen bij het laden van vakken | 3–4 |
| 4 | v0.0.4 | Mensen: verbeterd SDF-lichaam, 15–25k driehoeken + gebakken normal map, skelet ≥ 40 botten + skinning, gezicht (ogen, iris, wenkbrauwen, lippen, oren), huidshader (afgezwakte SSS), hair cards, kledinglaag; variatie (12 lichaamstypes × 10 kapsels × 30 kledingstukken); animaties lopen/rennen/sprinten/springen/vallen/opstaan + 9 loopstijlen, blending, voet-IK, actieve ragdoll; speler + 3e-persoons- en first-person-camera | Rondlopen met de speler, gezicht-close-up, ragdoll bij een val | 4–5 |
| 5 | v0.0.5 | 4 auto's (sedan, taxi, politie, sportwagen), 1 motor, 2 fietsen (o.a. Giveaway Bike II). Panelen met naden, interieur achter glas, lichten als echte lichtbronnen, wielen met remschijf/klauw, vering; lak met flakes + clearcoat, vuil/regen; schade (deuken, krassen, ruiten, losse delen, rook/vuur); arcade-rijmodel; in-/uitstappen + handen-IK | Rijden, driften, een auto in de prak rijden en de schade zien | 4–5 |
| 6 | v0.0.6 | Verkeer (verkeerslichten, voorrang, afslaan), voetgangers (stoep, oversteken, schrikken, wegrennen), politie 1–3 sterren met achtervolging en ontsnappen buiten zicht | 5 minuten rondrijden zonder vastlopend verkeer, politie ontsnappen lukt | 3 |
| 7 | v0.0.7 | Dag/nacht-cyclus (alle ramen/lantaarns/neon/koplampen als lichten), fysieke lucht, maan, sterren, wolken met schaduw, hoogte- en afstandsmist, volumetrisch licht, regen (natte straten, plassen, druppels op camera, spatten, strepen), weerovergangen, spot-schaduwen (max 4), bloom, lens flare, motion blur, DOF, korrel, vignet, CA — alles los aan/uit | De 5 verplichte screenshots (zie sectie 5) zien er goed uit | 3–4 |
| 8 | v0.0.8 | 3 missies (fietskoerier-tutorial, race, achtervolging) met cutscenes + Kokoro-stemmen, hoofdmenu met 3D-stad, pauze, SETTINGS (graphics, geluid, besturing, controller, loopstijl), kaart (M) + minimap, saveslots, vrij instelbare toetsen; geluid (motor per toerental, banden, ambient per tijd/weer, voetstappen per ondergrond) | Alle 3 missies uitspelen | 4–5 |
| — | **v0.1.0** (latest) | Bugfixes, prestatie-afstelling op deze pc, README met eerlijk lijstje, vergelijkingsbeelden | Alle punten uit "Klaar als" | 1–2 |

**Totaal: ongeveer 32–42 sessies.** Mijlpaal 1 en 4 zijn het meest risicovol (renderer-basis en mensen).

## 5. Controle per mijlpaal

1. CI bouwt de exe, maakt de assets, en maakt vaste screenshots (Linux/llvmpipe-testbuild).
2. Ik bekijk die screenshots zelf, en zet een vergelijking vorige ↔ nu in de release-notes (beelden als release-bijlage).
3. Ik start de Windows-exe op deze pc met `--appdata <tijdelijke map>`, en controleer elke 100 ms `Process.Responding`. Ik meet de laadtijd tot het hoofdmenu en de fps op LOW en HIGH (1080p, vaste camerarit). Die cijfers komen in de notes.
4. Pas dan `gh release create v0.0.x --latest=false`.

"Skip de test" → de lange CI-screenshotreeks valt weg; de exe-check op deze pc blijft.

Verplichte screenshotreeks voor v0.1.0: natte straten met reflecties · nacht met lichten en bloom · close-up gezicht · close-up auto met interieur en schade · de wijk in de mist.

## 6. Wat ik van jou nodig heb / open punten

1. **"Ja"** op dit plan (of aanpassingen).
2. **Kokoro**: de stemmen worden lokaal op deze pc gemaakt met de kit uit deel 1 (`Downloads\zach\kit`), net als in deel 1, en de mp3's worden gecommit. CI kan Kokoro niet draaien zonder het model te downloaden. Akkoord?
3. **Namen** (besloten): de stad heet **Big Giveaway City**, met wijken als Freebie Heights, Raffle Row, Prize Docks, Bonus Park en Jackpot Bridge. Zie `gameplan.md`.
4. **Pc-versie van deel 1-saves**: hoort niet in v0.1.0, gaat naar de backlog.
