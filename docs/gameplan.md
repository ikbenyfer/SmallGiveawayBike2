# Small Giveaway Bike II

Status: goedgekeurd (30-11-2026). Bronnen: `../Small Giveaway Bike II - prompt.md` (hele game) en `../Small Giveaway Bike II - prompt v0.1 Windows.md` (v0.1.0). Bij twijfel gelden die prompts.

## Pitch
Een eigen open-wereldgame in **Big Giveaway City**, een donkere, natte havenstad. Fietsen, motoren en auto's zijn het hart van het spel. De Giveaway Bike-crew uit deel 1 is een bezorg- en racebedrijf geworden: jij bezorgt, racet en ontsnapt aan de politie.

## De stad: Big Giveaway City
Alle wijken hebben namen die bij "giveaway" horen:

| Wijk | Karakter | In v0.1.0? |
|---|---|---|
| **Freebie Heights** | centrum met hoge gebouwen, kantoren, neon | ja (stuk) |
| **Raffle Row** | woonwijk met bakstenen rijtjeshuizen, brandtrappen | ja |
| **Prize Docks** | kade aan het water met een haventje, loodsen, kranen | ja |
| **Bonus Park** | park met bomen, paden, vijver | ja |
| **Jackpot Bridge** | brug over het water | ja |
| Coupon Yards | industrieterrein | later |
| Lucky Draw | buitenwijken | later |
| The Giveaway Ring | snelweg rondom de stad | later |

Het gebied van v0.1.0 (ca. 600 × 600 m) heet samen **Old Giveaway**.

## Core gameplay loop
Rondlopen → voertuig pakken (fiets, motor, auto) → rijden en driften door het verkeer → missie starten → bezorgen, racen of achtervolgen → politie (sterren) ontwijken → beloning → volgende missie of vrij rondrijden.

## Game rules (v0.1.0)
- Elk voertuig kan worden betreden en verlaten; voertuigen raken zichtbaar beschadigd.
- Verkeer houdt zich aan verkeerslichten en voorrang; voetgangers reageren op gevaar.
- Overtredingen en aanrijdingen geven 1–3 sterren; buiten zicht van de politie blijven laat de sterren zakken.
- Missies hebben checkpoints en een doel, en kunnen mislukken (te laat, voertuig kapot, opgepakt).

## Win / lose conditions
Per missie: halen of mislukken (opnieuw proberen). Vrij spel heeft geen einde. Voortgang staat in saveslots.

## Art style
3D, derde persoon (first person als optie). Donker, filmisch, licht ontkleurd en warm gegradeerd; natte straten, zware schaduwen, een blauwgrijze waas in de verte. Het technische niveau en de sfeer van GTA IV (2008), met een volledig eigen stad, namen, personages, voertuigen, HUD en menu's. PBR-materialen, alles procedureel gemaakt in CI. Logo: `assets/logo_ii.png`.

## Audio direction
Diegetisch: motoren per toerental, banden, voetstappen per ondergrond, stadsambient per tijd en weer. Stemmen in cutscenes via Kokoro (lokale TTS, zoals deel 1).

## Player goals
Kort: een missie halen, aan de politie ontsnappen. Lang (latere versies): 40 missies in 4 hoofdstukken, garage en huis uitbreiden.

## Anti-goals
- Geen kopie van GTA IV of een andere game (stad, logo's, voertuigen, personages, muziek, HUD, menu's).
- Geen Unity/Unreal, geen gesloten libraries.
- Geen gedownloade assets zonder expliciete toestemming.
- Niets "fotorealistisch" noemen wat dat niet is.

## References
- GTA IV (2008): alleen technisch niveau en sfeer.
- Small Giveaway Bike 1 (v7.1.1): SDF-modellen, loopstijlen, missie-opzet, Kokoro-stemmen.

## Inhoud uit deel 1
Alles uit deel 1 komt terug, in veel betere kwaliteit (wens gebruiker 30-11-2026): winkels (BLOCK ARMS, GIVEAWAY BURGER, BLOCK GYM, DRIP, BLING, GIVEAWAY MART, BLOCK SPRAY), wapens, kassa-overval, politie, missies, loopstijlen, huis en garage, REAL NL, online, ARCADE MODE, vliegen. Wapens en winkels zitten in v0.1.0; de rest staat in `backlog.md`.

## Open questions
- Kokoro: stemmen lokaal maken en mp3's committen (voorstel, nog niet expliciet bevestigd; nodig vanaf mijlpaal 8).

## Verhaal (v0.1.0)

Je komt aan in **Big Giveaway City** en gaat klussen voor de **Giveaway Guy**, die de stad al jaren gratis spullen geeft.
Via straatracer **Coach Dre** en **Nina** (de crew) ontdek je dat **Vince Jackpot** elke giveaway in de stad wil inpikken.
Acht missies, op volgorde open (gedane missies zijn opnieuw te spelen):

| # | Missie | Van | Wat je doet | Beloning |
|---|---|---|---|---|
| 1 | Eerste rit | Giveaway Guy | Fietskoerier: bestelling bij Giveaway Burger ophalen en op tijd bezorgen | $500 |
| 2 | Straatrace | Coach Dre | Race tegen 3 rijders door de checkpoints | $1.500 |
| 3 | Achtervolging | Nina | Rico (stal de kas) klemrijden | $2.000 |
| 4 | Geldtransport | Nina | De kas naar de Giveaway Bank rijden, 2 sterren, max 50% schade | $3.000 |
| 5 | Nep-posters | Giveaway Guy | Te voet 4 nep-posters van Jackpot weghalen binnen de tijd | $1.500 |
| 6 | De geldwagen | Nina | Jackpot's geldwagen rammen, de tas pakken, 3 sterren afschudden | $8.000 |
| 7 | Dre's garage | Coach Dre | Jackpot's mannen tegenhouden met de Hollis P9 | $4.000 |
| 8 | Jackpot | Nina | Finale: Vince Jackpot in zijn gouden Kestrel klemrijden, daarna de slotscène | $25.000 |

Neergaan (gezondheid 0): je wordt wakker bij **Jouw huis**, -$100, een lopende missie mislukt.
Stemmen: Kokoro (lokaal, Engels); ondertitels Nederlands.
