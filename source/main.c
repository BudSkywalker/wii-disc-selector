#include <gccore.h>
#include <fat.h>
#include <stdlib.h>
#include <wiiuse/wpad.h>
#include <asndlib.h>

#include "main.h"
#include "io.h"
#include "drawers.h"
#include "select_sound.h"

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    initVideo();
    initGX();

	beginFrame();

	drawSolidRect(0, 0, SCREEN_W, SCREEN_H, (GXColor){0, 0, 0, 255});
		
	endFrame();
    ASND_Init();
    ASND_Pause(0);

    WPAD_Init();
    WPAD_SetDataFormat(WPAD_CHAN_0, WPAD_FMT_BTNS_ACC_IR);

    fatInitDefault();

    cursorTex = loadEmbeddedTexture("Cursor.png");
	backgroundTex = loadEmbeddedTexture("Background.png");
	selectedTex = loadEmbeddedTexture("Selected.png");
	
    loadGamesInfo(getEmbeddedGamesInfo());

    for (int i = 0; i < gameCount; i++)
        games[i].cover = loadEmbeddedTexture(games[i].img);

    ir_t ir;
    
    int cols = 4;
    int selectedIndex = 0;
    int selectedScale = 16;
    int startX = 40;
    int startY = 40;
    int paddingX = 80;
    int paddingY = 40;
    bool hasSelectedGame = false;
	
	int scrollOffset = 0;
	int selectionStart = -1;
	int currentY = 0;
	int scrollDelta = 10;
	int passedScrollDelta = true;
    int paddedTileHeight = (TILE_SIZE + paddingY);
	int clampY = -(gameCount / cols) * paddedTileHeight;

    int voice = 0;
    int maxVoices = 16;

    while (!hasSelectedGame)
    {
        int oldSelectedIndex = selectedIndex;

        // Handle UI Input
        WPAD_ScanPads();
        u32 buttonsDown = WPAD_ButtonsDown(0);
		u32 buttonsHeld = WPAD_ButtonsHeld(0);
		u32 buttonsUp = WPAD_ButtonsUp(0);

        if (buttonsDown & WPAD_BUTTON_HOME)
            break;

		WPAD_IR(WPAD_CHAN_0, &ir);

        if (ir.valid)
        {
			if (buttonsHeld & WPAD_BUTTON_A)
			{
				scrollOffset -= currentY - ir.y;
				
				if (selectionStart - currentY > scrollDelta ||
					selectionStart - currentY < -scrollDelta)
					passedScrollDelta = true;
					
				scrollOffset = clamp(scrollOffset, clampY + SCREEN_H - paddedTileHeight - startY, 0);
			}
			
			currentY = ir.y;		
			
            int col = (ir.x - startX) / (TILE_SIZE + paddingX);
            int row = (ir.y - startY - scrollOffset) / (TILE_SIZE + paddingY);

            if (col >= 0 && col < cols && row >= 0)
            {
                int hoverIndex = row * cols + col;
                if (hoverIndex >= 0 && hoverIndex < gameCount)
                {
                    int localX = (int)ir.x - (startX + col * (TILE_SIZE + paddingX));
                    int localY = (int)ir.y - (startY + scrollOffset + row * paddedTileHeight);

                    if (localX >= 0 && localX < TILE_SIZE &&
                        localY >= 0 && localY < TILE_SIZE)
                    {
                        selectedIndex = hoverIndex;
                    }
                }
            }
		}
		
		if ((buttonsUp & WPAD_BUTTON_A) && !passedScrollDelta && gameCount > 0)
		{
            if (writeSelectedGame(games[selectedIndex].file)) 
            {
                hasSelectedGame = true;
            }
		}
		
        if ((buttonsDown & WPAD_BUTTON_A))
        {
			selectionStart = currentY;
			passedScrollDelta = false;
        }

		bool updateScrollOffset = false;
        if (buttonsDown & WPAD_BUTTON_LEFT)
        {
			selectedIndex -= 1;
			updateScrollOffset = true;
		}

        if (buttonsDown & WPAD_BUTTON_RIGHT)
        {
			selectedIndex += 1;
			updateScrollOffset = true;
		}

        if (buttonsDown & WPAD_BUTTON_UP)
		{
            selectedIndex -= cols;
			updateScrollOffset = true;
		}

        if (buttonsDown & WPAD_BUTTON_DOWN)
        {
			selectedIndex += cols;
			updateScrollOffset = true;
		}
		
        selectedIndex = clampIndex(selectedIndex, gameCount);

        if (oldSelectedIndex != selectedIndex)
        {
            voice = (voice + 1) % maxVoices;

            ASND_StopVoice(voice);
            ASND_SetVoice(voice, VOICE_MONO_16BIT_LE, 32000, 0, select_raw, select_raw_len, 128, 128, NULL);
        }
		
		if (updateScrollOffset)
		{
            int newScrollOffset = clamp(-(selectedIndex / cols) * paddedTileHeight, clampY, 0);
            if (newScrollOffset < scrollOffset - SCREEN_H + TILE_SIZE)
                scrollOffset = newScrollOffset + SCREEN_H - TILE_SIZE - paddingY - startY;
            if (scrollOffset < newScrollOffset)
                scrollOffset = newScrollOffset;
		}

        beginFrame();

		drawSolidRect(0, 0, SCREEN_W, SCREEN_H, (GXColor){0, 0, 0, 255});

        // Render grid
        for (int i = 0; i < gameCount; i++)
        {
            int col = i % cols;
            int row = i / cols;

            int x = startX + col * (TILE_SIZE + paddingX);
            int y = startY + scrollOffset + row * (TILE_SIZE + paddingY);
			int offset = (TILE_SIZE - games[i].scale) / 2;
			
            if (games[i].cover)
            {
                drawTexturedQuad(games[i].cover, (f32)x + offset, (f32)y + offset, (f32)games[i].scale, (f32)games[i].scale);
				drawTexturedQuad(backgroundTex, (f32)x - BACKGROUNDSIZE + offset, (f32)y - BACKGROUNDSIZE + offset, (f32)games[i].scale + BACKGROUNDSIZE, (f32)games[i].scale + BACKGROUNDSIZE);
            }
			
            if (i == selectedIndex)
            {
				drawTexturedQuad(selectedTex, (f32)x - BACKGROUNDSIZE + offset, (f32)y - BACKGROUNDSIZE + offset, (f32)games[i].scale + BACKGROUNDSIZE, (f32)games[i].scale + BACKGROUNDSIZE);
                
                if (games[i].scale < TILE_SIZE + selectedScale)
                    games[i].scale++;
            }
            else if (games[i].scale > TILE_SIZE)
            {
                    games[i].scale--;                
            }

        }

        if (ir.valid)
        {
            drawTexturedQuad(cursorTex, ir.x - 48, ir.y - 48, 96, 96);
        }

        endFrame();
    }

    for (int i = 0; i < gameCount; i++)
        freeTexture(games[i].cover);
    
    freeTexture(cursorTex);

    fatUnmount("sd");
    
    return 0;
}
