#!/bin/bash

DOLPHIN="org.DolphinEmu.dolphin-emu"
WII_MENU="0000000100000002"

NAND="$HOME/.var/app/org.DolphinEmu.dolphin-emu/data/dolphin-emu/Wii"
SELECTION="$NAND/shared2/selected_game.txt"

launch_dolphin() 
{
    local game="$1"
	
	echo "loading game $game"

    flatpak kill org.DolphinEmu.dolphin-emu 2>/dev/null || true
	
	if [ -n "$game" ]; then
		echo "Launching dolphin with game $game"
		flatpak run "$DOLPHIN" -n "$WII_MENU" -C "Dolphin.Core.DefaultISO=$game"
	else
		echo "Launching dolphin without disc"
		flatpak run "$DOLPHIN" -n "$WII_MENU"
	fi
}

CURRENT_GAME=""

while true; do
    rm -f "$SELECTION"

    echo "Starting Wii Menu..."
    launch_dolphin $CURRENT_GAME &
    DOLPHIN_PID=$!

    GAME_PATH=""

    while kill -0 "$DOLPHIN_PID" 2>/dev/null; do
        if [ -s "$SELECTION" ]; then
            GAME=$(tr -d '\r\n' < "$SELECTION")

            if [ -n "$GAME" ]; then
				GAME_PATH="$HOME/Games/$GAME"
                break
            fi
        fi

        sleep 0.25
    done

    if [ -z "$GAME_PATH" ]; then
        wait "$DOLPHIN_PID" 2>/dev/null
        echo "Dolphin closed."
        exit 0
    fi

	if [ ! -f "$GAME_PATH" ]; then
		echo "Selected game not found: $GAME_PATH"
		rm -f "$SELECTION"
		continue
	fi

    echo "Selected game: $GAME_PATH"
    echo "Restarting Dolphin with selected disc..."

    flatpak kill "$DOLPHIN" 2>/dev/null || true
    wait "$DOLPHIN_PID" 2>/dev/null
	
	CURRENT_GAME="$GAME_PATH"
done