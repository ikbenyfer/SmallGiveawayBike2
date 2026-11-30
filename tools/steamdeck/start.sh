#!/bin/bash
# Start Small Giveaway Bike II (Linux / Steam Deck). Meegeleverde SDL2 in lib/ als het systeem er geen heeft.
cd "$(dirname "$0")" || exit 1
export LD_LIBRARY_PATH="$PWD/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
# Steam Deck: volledig scherm; de eerste keer kwaliteit LOW (daarna geldt wat je in SETTINGS kiest)
if [ ! -f "$HOME/.local/share/SmallGiveawayBike2/SGB2/settings.txt" ]; then
    exec ./SmallGiveawayBike2 --fullscreen --quality low "$@"
fi
exec ./SmallGiveawayBike2 --fullscreen "$@"
