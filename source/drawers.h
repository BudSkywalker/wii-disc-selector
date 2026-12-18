#ifndef DRAWERS_H
#define DRAWERS_H

#include <gccore.h>
#include "io.h"

#define SCREEN_W 1920
#define SCREEN_H 1080
#define TEX_W 256
#define TEX_H 256
#define BACKGROUNDSIZE 16

extern Texture *cursorTex;
extern Texture *backgroundTex;
extern Texture *selectedTex;

void initVideo(void);
void initGX(void);
void beginFrame(void);
void endFrame(void);

Texture *loadEmbeddedTexture(const char *name);
void freeTexture(Texture *tex);

void drawTexturedQuad(Texture *tex, f32 x, f32 y, f32 w, f32 h);
void drawSolidRect(f32 x, f32 y, f32 w, f32 h, GXColor color);
void drawRectOutline(f32 x, f32 y, f32 w, f32 h, f32 thickness, GXColor color);

#endif
