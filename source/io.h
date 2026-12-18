#ifndef DISCSELECTOR_IO_H
#define DISCSELECTOR_IO_H

#include <gccore.h>
#include <stdbool.h>

#define MAX_SIZE 256

typedef struct Texture
{
    int width;
    int height;
    void *data;
    GXTexObj texObj;
} Texture;

typedef struct Game
{
    char name[MAX_SIZE];
    char file[MAX_SIZE];
    char img[MAX_SIZE];
    int scale;
    Texture *cover;
} Game;

extern Game games[MAX_SIZE];
extern int gameCount;

extern const char embeddedGamesInfo[];

const char *getEmbeddedGamesInfo(void);

char *loadFile(const char *path);
int splitLine(char *line, char **name, char **file, char **img);
int clamp(int source, int min, int max);
int clampIndex(int index, int max);
void loadGamesInfo(const char *text);
bool writeSelectedGame(const char *gamePath);

#endif
