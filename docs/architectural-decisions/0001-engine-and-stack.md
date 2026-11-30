# ADR 0001: Eigen C11-engine met OpenGL 3.3 deferred renderer, alleen CI-builds

## Status
accepted

## Date
2026-11-30

## Context
Small Giveaway Bike II moet op de pc het grafische niveau van GTA IV (2008) halen, en moet ook op de iGPU van de testpc (Ryzen 5 5650U, Vega 7) HIGH op 1080p met ≥ 30 fps halen. De gebruiker wil een eigen, open engine in C (zoals deel 1), zonder Unity of Unreal, met alleen kleine open libraries. Er mag lokaal niets geïnstalleerd worden: alles bouwt in GitHub Actions. Deel 1 liep vast bij het opstarten doordat modellen tijdens het laden werden gebouwd (v7.1.0, 25 s).

## Decision
Eigen engine in C11 op SDL2. Renderer: OpenGL 3.3 core, deferred (G-buffer), HDR, lichtvolumes. Alle modellen en textures worden in CI gebakken (.glb, .png); bij het opstarten wordt alleen geladen, op achtergrondthreads. Windows-build via MinGW-w64 op Ubuntu; een Linux-testbuild met Mesa llvmpipe maakt in CI de screenshots. Art-stijl: donker, filmisch, licht ontkleurd en warm; PBR met procedurele textures.

## Consequences
### Positive
- Volledige controle over prestaties op de iGPU; alles open en van ons.
- Deferred maakt honderden lichten mogelijk (lantaarns, koplampen, ramen).
- Geen laadwerk bij het opstarten → snel en nooit vastlopend.

### Negative
- Alles zelf bouwen (renderer, animatie, physics, audio): veel werk.
- Geen lokale compiler: elke build kost een CI-ronde (enkele minuten).
- GL 3.3 heeft geen compute shaders: sommige effecten worden fragment-shader-passes.

## Alternatives considered
- **Unity / Unreal:** afgewezen door de gebruiker (alles moet van ons en open blijven).
- **Vulkan / D3D11:** sneller op de CPU, maar veel meer code en geen eenvoudige weg naar de latere GLES-platforms.
- **OpenGL 4.5 als minimum:** compute shaders zouden helpen, maar 3.3 draait op meer oude pc's; 4.x wordt optioneel gebruikt.

## Related
- `docs/plan-v0.1.0.md`, `docs/milestones/01-renderer-basis.md`
