# Credits

Small Giveaway Bike II gebruikt alleen kleine libraries met een open licentie. Ze zitten niet in de repo: GitHub Actions haalt ze op tijdens het bouwen.

| Library | Versie | Licentie | Bron | Gebruikt voor |
|---|---|---|---|---|
| SDL2 | 2.30.9 | zlib | https://github.com/libsdl-org/SDL | venster, OpenGL-context, invoer, controller, audio, threads |
| stb_image | 2.30 | public domain / MIT | https://github.com/nothings/stb | plaatjes laden |
| stb_image_write | 1.16 | public domain / MIT | https://github.com/nothings/stb | screenshots opslaan |
| stb_easy_font | 1.1 | public domain / MIT | https://github.com/nothings/stb | tekst in de F3-overlay |
| cgltf | 1.14 | MIT | https://github.com/jkuhlmann/cgltf | glTF-modellen laden (vanaf v0.0.2) |
| dr_mp3 | 0.6.x | public domain / MIT-0 | https://github.com/mackron/dr_libs | stemmen afspelen (vanaf v0.0.8) |
| zlib | 1.3.1 | zlib | https://github.com/madler/zlib | ingebouwd NL-kaartpakket uitpakken (vanaf v0.3.0) |

Alle modellen, textures en geluiden zijn zelf gemaakt in code. Stemmen: Kokoro (Apache 2.0), lokaal gegenereerd.

Logo: gebaseerd op het logo van Small Giveaway Bike 1 (eigen werk), met "II" toegevoegd door `tools/make_logo_ii.py`.

## REAL NL (kaartgegevens, vanaf v0.3.0)
De echte Nederlandse kaart (gebouwen, wegen met straatnamen, water, terrein en postcodes) komt uit open data, allemaal **CC BY 4.0**:
- **3D BAG** (TU Delft / 3DGI): gebouwen met hun echte hoogte
- **BAG** en **TOP10NL** (Kadaster, via PDOK): plattegronden, wegen met straatnamen, water en terrein
- **PDOK Locatieserver**: postcode naar coördinaten

Het ingebouwde pakket met Heemskerk en Beverwijk (`assets/nl_hb.pak`) en de code om de gegevens te lezen komen uit Small Giveaway Bike 1 (eigen werk).
