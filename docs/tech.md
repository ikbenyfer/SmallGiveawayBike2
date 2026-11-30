# Tech stack

## Engine / runtime
- **Engine:** eigen engine (SGB2), geschreven in C11
- **Grafisch:** OpenGL 3.3 core profile; 4.x-functies alleen als de kaart ze heeft
- **Target platforms:** v0.1.0 alleen Windows x64. De code blijft platform-neutraal (SDL2), zodat CI ook een Linux-testbuild kan maken voor screenshots.

## Libraries / frameworks

Allemaal klein, open licentie, opgehaald door CI (niet in git). Zie `CREDITS.md`.

| Library | Versie | Licentie | Doel |
|---|---|---|---|
| SDL2 | 2.30.9 | zlib | venster, GL-context, invoer, controller, audio-device, threads |
| stb_image | 2.30 | public domain / MIT | plaatjes laden |
| stb_image_write | 1.16 | public domain / MIT | screenshots (PNG) |
| stb_easy_font | 1.1 | public domain / MIT | tekst in de F3-overlay en debug |
| cgltf | 1.14 | MIT | .glb-modellen laden (vanaf mijlpaal 2) |
| dr_mp3 | 0.6.x | public domain / MIT-0 | Kokoro-stemmen afspelen (vanaf mijlpaal 8) |

GL-functies worden zelf geladen (`src/platform/gl.c`) via `SDL_GL_GetProcAddress`: geen extra loader-library.

## Tooling
- **Build:** alleen GitHub Actions. Windows: MinGW-w64 cross-compile op Ubuntu (met de apt-mirrorstap uit deel 1). Linux-testbuild: gcc + Xvfb + Mesa llvmpipe (voor screenshots).
- **Testing:** het spel zelf heeft testmodi:
  - `--shot <naam>` maakt screenshots vanaf vaste camerastandpunten (PNG);
  - `--bench <sec>` meet fps en frametijd op een vaste camerarit;
  - `--appdata <map>` gebruikt een aparte opslagmap.
  `tools/wincheck/wincheck.ps1` start de exe op deze pc, controleert elke 100 ms `Process.Responding` en leest de laadtijd en fps uit.
- **Asset-generators** (vanaf mijlpaal 2): C-programma's in `tools/` die in CI textures (.png) en modellen (.glb, 3 LODs) bakken.
- **Asset / binary storage:** geen Git LFS. Gegenereerde data zit niet in git; alleen in de release-zip.

## Project layout
```
src/core/      wiskunde, log, jobsysteem (threads), tijd, bestanden
src/platform/  GL-loader, venster/invoer (SDL2)
src/render/    renderer: gbuffer, lights, shadows (CSM), ssao, post (exposure, tonemap, LUT), overlay
src/game/      camera, testscène, later speler/wereld
shaders/       GLSL 330-shaders (worden naast de exe meegeleverd)
tools/         generators, wincheck, logo
third_party/   (alleen in CI) SDL2, stb, cgltf
docs/          gameplan, tech, ADR's, mijlpalen, backlog, STATE
```

## Renderer (doel)
Deferred, HDR (RGBA16F), eye adaptation, ACES + 3D-LUT, CSM 4 cascades (PCF/PCSS), SSAO half-res + bilaterale blur, SSR + reflection probes, TAA/FXAA, volumetrisch licht, fysieke lucht, mist, regen, bloom, lens flare, motion blur, DOF, filmkorrel, vignet, CA.

G-buffer (20 bytes/pixel):
| RT | Formaat | Inhoud |
|---|---|---|
| 0 | RGBA8 | albedo.rgb, materiaal-AO |
| 1 | RG16F | normaal (octahedral, wereldruimte) |
| 2 | RGBA8 | roughness, metallic, specular, flags |
| 3 | R11G11B10F | emissie |
| D | DEPTH32F | diepte |

Lichten: lichtvolumes (bollen, instanced, additief) over de G-buffer. Werkt op GL 3.3, honderden lichten.

## Conventions
- **Code:** C11, `snake_case` voor functies en variabelen, `PascalCase` voor typen, modules met prefix (`r_` render, `gl_` platform, `job_` jobs).
- **Commentaar en UI-tekst:** Nederlands (UI-teksten in het spel: Engels, zoals deel 1).
- **Shaders:** `shaders/<pass>.vert|frag`, GLSL `#version 330 core`.
- **Nooit blokkeren:** alles dat langer dan een frame kan duren, gaat via het jobsysteem.

## Out-of-scope dependencies
- Unity, Unreal, Godot, bgfx en andere grote engines/frameworks: de engine blijft van ons (prompt §1.3).
- GLEW/glad: niet nodig, eigen loader.
- SDL2_mixer: eigen mixer op SDL-audio, zodat motorgeluid per toerental mogelijk is.
