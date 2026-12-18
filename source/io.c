#include "io.h"
#include "drawers.h"
#include "main.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ogc/isfs.h>

Game games[MAX_SIZE];
int gameCount = 0;

const char *getEmbeddedGamesInfo(void)
{
    return embeddedGamesInfo;
}

char* loadFile(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;

    fseek(f, 0, SEEK_END);
    int size = ftell(f);
    rewind(f);

    char *buffer = malloc(size + 1);
    if (!buffer)
    {
        fclose(f);
        return NULL;
    }

    fread(buffer, 1, size, f);
    buffer[size] = '\0';

    fclose(f);
    return buffer;
}

int splitLine(char *line, char **name, char **file, char **img)
{
    char *p1 = strchr(line, '|');
    if (!p1) return 0;
    *p1 = 0;

    char *p2 = strchr(p1 + 1, '|');
    if (!p2) return 0;
    *p2 = 0;

    *name = line;
    *file = p1 + 1;
    *img  = p2 + 1;

    return 1;
}

int clamp(int source, int min, int max)
{
	if (source < min)
		return min;
		
	if (source > max)
		return max;
	
	return source;
}

int clampIndex(int index, int max)
{
    if (index < 0) return 0;
    if (index >= max) return max -1;
    return index;
}

void loadGamesInfo(const char *text)
{
    if (!text)
        return;

    char *file = malloc(strlen(text) + 1);
    if (!file)
        return;

    strcpy(file, text);

    char *line = strtok(file, "\r\n");
    while (line && gameCount < MAX_SIZE)
    {
        char *name, *gameFile, *img;
        if (splitLine(line, &name, &gameFile, &img))
        {
            strncpy(games[gameCount].name, name, MAX_SIZE - 1);
            games[gameCount].name[MAX_SIZE - 1] = '\0';

            strncpy(games[gameCount].file, gameFile, MAX_SIZE - 1);
            games[gameCount].file[MAX_SIZE - 1] = '\0';

            strncpy(games[gameCount].img, img, MAX_SIZE - 1);
            games[gameCount].img[MAX_SIZE - 1] = '\0';

            games[gameCount].cover = NULL;
            games[gameCount].scale = TILE_SIZE;
            gameCount++;
        }

        line = strtok(NULL, "\r\n");
    }

    free(file);
}

bool writeSelectedGame(const char *gamePath)
{
    const char *path = "/shared2/selected_game.txt";

    if (ISFS_Initialize() < 0) {
        printf("ISFS initialization failed!\n");
        return false;
    }

    // Remove the previous selection, if one exists.
    ISFS_Delete(path);

    // Create a new file with read/write permissions.
    if (ISFS_CreateFile(path, 0, 3, 3, 3) < 0) {
        printf("Could not create selection file!\n");
        return false;
    }

    s32 fd = ISFS_Open(path, ISFS_OPEN_WRITE);
    if (fd < 0) {
        printf("Could not open selection file!\n");
        return false;
    }

    u32 length = strlen(gamePath);
    s32 written = ISFS_Write(fd, gamePath, length);

    ISFS_Close(fd);

    if (written != (s32)length) {
        printf("Could not write complete selection!\n");
        return false;
    }

    return true;
}
