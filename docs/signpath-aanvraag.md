# Launcher ondertekenen met SignPath (gratis)

Doel: `SmallGiveawayBikeLauncher.exe` krijgt een digitale handtekening ("Uitgever: SignPath Foundation"),
zodat virusscanners hem niet meer als onbekend programma flaggen. De repo is er al klaar voor:
licentie (MIT), `docs/code-signing-policy.md`, `.signpath/artifact-configuration.xml` en de CI-job `launcher`.

## 1. Aanvragen (jij, eenmalig, ongeveer 10 minuten)

1. Ga naar **https://signpath.org/apply** en vul het formulier in:
   - **Project:** Small Giveaway Bike (launcher)
   - **Repository:** https://github.com/ikbenyfer/SmallGiveawayBike2
   - **License:** MIT
   - **Wat wordt ondertekend:** `SmallGiveawayBikeLauncher.exe`, gebouwd door GitHub Actions uit `tools/launcher/Launcher.cs`
   - **Code signing policy:** https://github.com/ikbenyfer/SmallGiveawayBike2/blob/main/docs/code-signing-policy.md
   - **Beschrijving (Engels):** "Open-source launcher that installs, updates and starts the open-source games
     Small Giveaway Bike 1 and II from their public GitHub releases."
2. Wacht op de goedkeuring per e-mail. Dat duurt meestal een paar dagen tot een paar weken.

## 2. Na de goedkeuring (jij, ongeveer 10 minuten)

1. Log in op **https://app.signpath.io** met het account dat je krijgt.
2. Installeer de **SignPath GitHub App** op de repo (SignPath legt uit waar).
3. Controleer of er een project **SmallGiveawayBike2** bestaat met:
   - signing policy **release-signing**
   - artifact configuration **launcher-zip**: plak de inhoud van `.signpath/artifact-configuration.xml`
4. Maak bij je gebruiker een **API-token** aan (een "CI user" met de rol *Submitter*).
5. Zet in GitHub: **repo > Settings > Secrets and variables > Actions**
   - bij **Secrets** een nieuw geheim `SIGNPATH_API_TOKEN` met dat token;
   - bij **Variables** een nieuwe variabele `SIGNPATH_ORGANIZATION_ID` met je organisatie-ID (staat in SignPath).

   Een token is een wachtwoord: plak het alleen in GitHub zelf, niet in de chat.
6. Zeg het tegen Claude. Vanaf dan:
   - bouwt elke push de launcher;
   - vraagt CI SignPath om een handtekening, die jij in SignPath goedkeurt;
   - komt de ondertekende exe als `SmallGiveawayBikeLauncher.exe` bij de releases.

## Goed om te weten

- Bij de eerste downloads kan **Windows SmartScreen** nog "onbekende app" zeggen, tot de exe genoeg reputatie heeft.
  Dat gaat vanzelf over. De handtekening is wat virusscanners zoals Malwarebytes nodig hebben.
- Zonder de stappen hierboven blijft alles gewoon werken; de exe is dan alleen niet ondertekend.
- Tot die tijd is de PowerShell-launcher (`tools/launcher/install_launcher.ps1`) de versie die nergens wordt geflagd.
