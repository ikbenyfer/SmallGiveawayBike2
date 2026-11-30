# Milestone 04: Voertuigen met crashschade (v0.0.4)

## Status
eerste versie in v0.0.4 (30-11-2026)

## Objective
Eigen voertuigen op hoog niveau: auto's met losse panelen, interieur achter doorzichtig glas, echte lichten en schade die je ziet (deuken, krassen, barstende en brekende ruiten, loshangende en afvallende panelen, rook en vuur), plus motor en fietsen. Arcade-rijgevoel met gewicht, overhellen, remmen en driften.

## Scope
- `tools/blender/vehicles.py`: Ardent (sedan), Volta Cab (taxi), Interceptor (politie), Kestrel GT (sport), Rattler 650 (motor), Giveaway Bike II (koeriersfiets met bak), Trail X (racefiets). Carrosserie als loft van doorsneden, panelen SHELL/HOOD/TRUNK/DOOR_*/BUMPER_* met naden, GLASS, INTERIOR, WHEEL (band, velg, spaken, remschijf, remklauw), SHELL_LOD1
- Engine: onderdelen per model, forward-pass voor glas (fresnel, barsten, kapotte ruiten), lak met flakes, vuil (neemt toe met rijden), krassen, lichten (koplampen, remlichten, knipperlichten, zwaailicht, taxibord) als echte lichtbronnen
- Schade: deuken via vertex-deformatie (eigen meshkopie per beschadigd voertuig), panelen hangen (scharnier) en vallen eraf (brokstukken met zwaartekracht), motorschade → rook → vuur (deeltjes + vuurlicht)
- Rijden: arcade-model, handrem-drift, overhellen in bochten (motor/fiets), botsingen met gebouwen en voertuigen
- In- en uitstappen (F), zit-/trap-/rijhouding van de speler

## Out of scope
- Echte physics-modus (backlog), verkeer (mijlpaal 6), regen die vuil wegspoelt (mijlpaal 7), aanrijden van voetgangers met ragdoll (mijlpaal 6)

## Acceptance criteria
- [x] CI bouwt alle 7 voertuigen — test: assets-job (`veh_*`)
- [ ] Close-up van een auto met interieur zichtbaar door het glas — shot `26_auto_interieur`
- [ ] Close-up van schade: deuken, gebarsten ruiten, losse panelen — shots `27`/`28`
- [ ] Rijden, driften, in- en uitstappen — verified by user playtest

## Notes
- Glas is doorzichtig via een forward-pass na de belichting (de deferred G-buffer kan geen transparantie).
