#!/bin/bash
# Installeert Small Giveaway Bike II op de Steam Deck (of een andere Linux-pc met Steam)
# en zet het spel in je Steam-bibliotheek. Start dit vanuit de bureaubladmodus.
set -u
SRC="$(cd "$(dirname "$0")" && pwd)"
DEST="$HOME/Games/SmallGiveawayBike2"

say() {
    echo "$1"
    if command -v kdialog >/dev/null 2>&1; then kdialog --title "Small Giveaway Bike II" --msgbox "$1" 2>/dev/null
    elif command -v zenity >/dev/null 2>&1; then zenity --info --title "Small Giveaway Bike II" --text "$1" 2>/dev/null
    fi
}

# 1. bestanden kopiëren
mkdir -p "$DEST"
if [ "$SRC" != "$DEST" ]; then
    cp -r "$SRC"/. "$DEST"/ || { say "Kopiëren naar $DEST is mislukt."; exit 1; }
fi
chmod +x "$DEST/SmallGiveawayBike2" "$DEST/start.sh" "$DEST/install.sh" 2>/dev/null

# 2. Steam even dicht (anders overschrijft Steam de bibliotheek bij afsluiten)
was_running=0
if pgrep -x steam >/dev/null 2>&1 || pgrep -f "steamwebhelper" >/dev/null 2>&1; then
    was_running=1
    steam -shutdown >/dev/null 2>&1 &
    for _ in $(seq 1 40); do
        pgrep -x steam >/dev/null 2>&1 || break
        sleep 0.5
    done
fi

# 3. in de bibliotheek zetten
if python3 "$DEST/add_to_steam.py" "$DEST"; then
    msg="Klaar! Small Giveaway Bike II staat in je Steam-bibliotheek (bij 'Niet-Steam').
Ga terug naar de gamemodus en start het daar. Geïnstalleerd in: $DEST"
else
    msg="Het spel staat in $DEST, maar toevoegen aan Steam lukte niet.
Voeg het zelf toe: Steam > Games > Niet-Steam-game toevoegen > $DEST/start.sh"
fi

# 4. Steam weer starten
if [ "$was_running" = 1 ]; then
    (nohup steam >/dev/null 2>&1 &)
fi
say "$msg"
