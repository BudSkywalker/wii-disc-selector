#!/bin/bash

DOLPHIN="org.DolphinEmu.dolphin-emu"
WII_MENU="0000000100000002"

NAND="$HOME/.var/app/org.DolphinEmu.dolphin-emu/data/dolphin-emu/Wii"
SELECTION="$NAND/shared2/selected_game.txt"

launch_menu() 
{
    flatpak kill org.DolphinEmu.dolphin-emu 2>/dev/null || true
    flatpak run "$DOLPHIN" -n "$WII_MENU"
}

launch_menu_with_game() 
{
    local game="$1"
	
	echo "loading game $game"

    flatpak kill org.DolphinEmu.dolphin-emu 2>/dev/null || true
    flatpak run "$DOLPHIN" -n "$WII_MENU" -C "Dolphin.Core.DefaultISO=$game"
}

while true; do
    rm -f "$SELECTION"

    echo "Starting Wii Menu..."
    launch_menu &
    DOLPHIN_PID=$!

    GAME=""

    while kill -0 "$DOLPHIN_PID" 2>/dev/null; do
        if [ -s "$SELECTION" ]; then
            GAME=$(tr -d '\r\n' < "$SELECTION")

            if [ -n "$GAME" ]; then
                break
            fi
        fi

        sleep 0.25
    done

    if ! kill -0 "$DOLPHIN_PID" 2>/dev/null; then
        wait "$DOLPHIN_PID"
        echo "Dolphin closed."
        exit 0
    fi

    rm -f "$SELECTION"
	
	GAME_PATH="$HOME/Games/$GAME"

	if [ ! -f "$GAME_PATH" ]; then
		echo "Selected game not found: $GAME_PATH"
		kill "$DOLPHIN_PID" 2>/dev/null
		wait "$DOLPHIN_PID" 2>/dev/null
		continue
	fi

    echo "Selected game: $GAME_PATH"
    echo "Restarting Dolphin with selected disc..."

    kill "$DOLPHIN_PID" 2>/dev/null
    wait "$DOLPHIN_PID" 2>/dev/null

    launch_menu_with_game "$GAME_PATH"
done

