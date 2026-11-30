# AGENTS.md

> Lees dit bestand **eerst**, elke sessie. `CLAUDE.md` verwijst hiernaar.

Dit project volgt de `make-game`-werkwijze. Improviseer het proces niet.

## Project
- **Titel:** Small Giveaway Bike II
- **Pitch:** eigen open-wereldgame in Big Giveaway City, een donkere natte havenstad; fietsen, motoren en auto's; grafisch op GTA IV-niveau (technisch en qua sfeer), maar volledig eigen.
- **Engine:** eigen engine, C11, OpenGL 3.3 core, SDL2 (zie `docs/tech.md`, ADR 0001)
- **Platform v0.1.0:** alleen Windows x64

## Bronnen van waarheid
- `docs/STATE.md` — overdracht van de vorige sessie. Altijd eerst lezen.
- `docs/plan-v0.1.0.md` — goedgekeurd plan met de 8 mijlpalen.
- `docs/gameplan.md`, `docs/tech.md`, `docs/milestones/`, `docs/architectural-decisions/`, `docs/backlog.md`.
- De prompts van de gebruiker: `../Small Giveaway Bike II - prompt.md` en `../Small Giveaway Bike II - prompt v0.1 Windows.md`.

## Harde regels (van de gebruiker)
1. **Antwoord altijd in het Nederlands.**
2. **Bouwen alleen via GitHub Actions.** Lokaal wordt niets geïnstalleerd.
3. **Geen downloads** van modellen, textures of muziek zonder expliciet "ja". Noem dan bestandsnaam, bron, licentie en grootte. Libraries die CI ophaalt staan in `CREDITS.md`.
4. **Nooit blokkeren:** het venster mag nooit vastlopen. Zwaar werk gaat via het jobsysteem (`src/core/jobs.c`). Bij het opstarten wordt niets gebouwd, alleen geladen.
5. **Voor elke release:** de Windows-exe op de pc van de gebruiker starten met `tools/wincheck/wincheck.ps1` (aparte `--appdata`, `Process.Responding`, laadtijd, fps) en de cijfers in de release-notes zetten. CI-screenshots zelf bekijken; vergelijking vorige ↔ nu in de notes.
6. **Releases:** tussenreleases `v0.0.x` met `--latest=false`; `v0.1.0` wordt latest. Patch = fix, minor = nieuw.
7. **"Skip de test"** = lange CI-tests overslaan; de exe-check op deze pc blijft.
8. **Eerlijk:** zeg wat wel/niet gelukt is en wat niet gecontroleerd is. Nooit "fotorealistisch" als het dat niet is.
9. **Repo blijft privé** tot de gebruiker ja zegt.
10. **Geen kopie van GTA IV** (namen, stad, logo's, voertuigen, HUD, menu's, muziek).
11. Deel 1 (`../Small Giveaway Bike 1`) niet aanpassen; alleen kopiëren.

## Architectuurregels
- C11, modules met prefix (`r_`, `gl_`, `job_`), Nederlands commentaar.
- GL-functies alleen via `src/platform/gl.h` (eigen loader).
- Shaders in `shaders/`, GLSL `#version 330 core`.
- Kwaliteitsinstellingen en elke drempelwaarde in één plek (`src/render/r_settings.h`), geen losse magische getallen in passes.

## Commando's
- **Build:** push naar `main` → GitHub Actions `build.yml` (Windows-zip + screenshots).
- **Exe-check:** `powershell -ExecutionPolicy Bypass -File tools/wincheck/wincheck.ps1 -Zip <pad naar zip>`
- **Testmodi van de exe:** `--appdata <map>`, `--shot all`, `--bench <sec>`, `--quality low|high`.

## Na elke wijziging
CI groen → screenshots bekijken → (bij release) wincheck → `docs/STATE.md` bijwerken → AC's in de mijlpaal afvinken.
