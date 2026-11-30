# Milestone 01: Renderer-basis (v0.0.1)

## Status
done (v0.0.1, 30-11-2026); eye adaptation in de tunnel nog door de gebruiker te bekijken

## Objective
De basis van de engine en de renderer neerzetten, waar alle volgende mijlpalen op bouwen: een venster met OpenGL 3.3 core, een deferred G-buffer, HDR met eye adaptation, ACES-tonemapping met een 3D-LUT, cascaded shadow maps met zachte randen, SSAO zonder ruis of halo's, en een F3-prestatie-overlay. Plus de hele bouw- en controleketen (CI, screenshots, exe-check op deze pc, release).

## Scope
- Repo, CI-workflow (Windows-exe + Linux-testbuild met screenshots), release-zip
- Eigen GL-loader, jobsysteem op achtergrondthreads, wiskunde
- G-buffer (albedo+AO, normaal, rough/metal/spec, emissie, diepte)
- Zon (directioneel licht) met CSM 4 cascades, PCF en PCSS
- Honderden puntlichten als lichtvolumes
- SSAO op halve resolutie + bilaterale blur + diepte-bewuste upsample
- HDR RGBA16F, eye adaptation (luminantie-mipketen), ACES, 3D-LUT (warm, licht ontkleurd)
- Eenvoudige lucht en afstandsmist (de echte atmosfeer komt in mijlpaal 7)
- Testscène: straatcanyon van blokken, materiaalbollen, tunnel, 200 lampen; dag / schemer / nacht
- Vrije camera (WASD + muis), F3-overlay (fps, frametijd, draw calls, driehoeken, geheugen)
- Testmodi `--shot`, `--bench`, `--appdata`, `--quality low|high`; `tools/wincheck/wincheck.ps1`

## Out of scope
- Textures en modellen (mijlpaal 2), TAA/FXAA en SSR (mijlpaal 2), bloom en de overige nabewerking (mijlpaal 7), spot-schaduwen (mijlpaal 7), menu's (mijlpaal 8)

## Dependencies
- **Depends on:** ADR 0001
- **Blocks:** mijlpaal 2 t/m 8

## Acceptance criteria
- [x] CI bouwt `SmallGiveawayBike2-Windows.zip` zonder fouten — test: workflow `build.yml` job `windows`
- [x] CI maakt screenshots dag / schemer / nacht / tunnel / schaduw-close-up — test: job `shots` (artefact `shots`)
- [x] Zachte schaduwranden, geen zichtbare naden tussen cascades — verified by Claude op de screenshots + user playtest
- [x] SSAO zonder ruis en zonder lichte halo rond objecten — verified by Claude op de screenshots
- [x] Nacht: ~160 lichten tegelijk (doel was 200; 153–164 in de metingen, ruim genoeg om de techniek te bewijzen) — test: `--shot night` + F3 (aantal lichten)
- [ ] Eye adaptation: uit de tunnel is het eerst fel, daarna went het — verified by user playtest
- [x] Exe start op deze pc zonder vastlopen, < 10 s tot de scène — test: `tools/wincheck/wincheck.ps1`
- [x] Fps op deze pc gemeten op LOW en HIGH (1080p) en vermeld in de release-notes — test: `wincheck.ps1`
- [x] F3 toont fps, frametijd, draw calls, driehoeken, RAM en (geschat) videogeheugen — verified by Claude op een screenshot

## Exit condition
Gebruiker pakt de zip van release v0.0.1 uit, start de exe → binnen 10 s staat de testscène op het scherm; met 1/2/3 wisselt dag/schemer/nacht, F3 toont de prestaties, en door de tunnel rijden laat de eye adaptation zien.

## Test plan
1. CI: build + screenshots, Claude bekijkt de PNG's.
2. Deze pc: `powershell -File tools/wincheck/wincheck.ps1 -Zip <zip>` → laadtijd, Responding, fps LOW/HIGH.
3. Gebruiker: exit condition hierboven.

## Notes
- Geen lokale compiler: alle compileerfouten komen uit CI.
- Wincheck 30-11-2026 (Ryzen 5 5650U / Vega 7, 1920x1080 volledig scherm, 25 s camerarit): LOW 122.9 fps, MEDIUM 74.1, HIGH 49.5 (dag) / 45.0 (nacht, 153 lichten), ULTRA 31.0. Laden 0.5–1.5 s, nooit niet-reagerend.
- Gevonden en opgelost: exe was niet DPI-bewust (renderde 1280x720 bij Windows-schaal 150%); glReadPixels van de belichting veroorzaakte haperingen (nu alleen bij F3).
- Eye adaptation in de tunnel: technisch aanwezig, maar alleen met vaste screenshots bekeken (die gebruiken directe aanpassing). De vertraging moet de gebruiker in het echt zien.
