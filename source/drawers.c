#include <gccore.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
#include <png.h>
#include <setjmp.h>
#include <wiiuse/wpad.h>

#include "io.h"
#include "assets.h"
#include "drawers.h"

static void *xfb[2] = {NULL, NULL};
static GXRModeObj *rmode = NULL;
static int fb = 0;
static void *gp_fifo = NULL;

static Mtx view;
static Mtx44 projection;

Texture *cursorTex = NULL;
Texture *backgroundTex = NULL;
Texture *selectedTex = NULL;

typedef struct
{
    const unsigned char *data;
    size_t size;
    size_t offset;
} PNGMemory;

static inline u32 rgbaToGX(u8 r, u8 g, u8 b, u8 a)
{
    return ((u32)r << 24) | ((u32)g << 16) | ((u32)b << 8) | a;
}

static void convertRGBA8ToGX(const u8 *src, int width, int height, u8 *dst)
{
    int x, y, x1, y1;
    u8 *p = dst;

    for (y = 0; y < height; y += 4)
    {
        for (x = 0; x < width; x += 4)
        {
            // AR block
            for (y1 = 0; y1 < 4; ++y1)
            {
                for (x1 = 0; x1 < 4; ++x1)
                {
                    int sx = x + x1;
                    int sy = y + y1;

                    u8 r = 0, a = 0;
                    if (sx < width && sy < height)
                    {
                        const u8 *s = &src[(sy * width + sx) * 4];
                        r = s[0];
                        a = s[3];
                    }

                    *p++ = a;
                    *p++ = r;
                }
            }

            // GB block
            for (y1 = 0; y1 < 4; ++y1)
            {
                for (x1 = 0; x1 < 4; ++x1)
                {
                    int sx = x + x1;
                    int sy = y + y1;

                    u8 g = 0, b = 0;
                    if (sx < width && sy < height)
                    {
                        const u8 *s = &src[(sy * width + sx) * 4];
                        g = s[1];
                        b = s[2];
                    }

                    *p++ = g;
                    *p++ = b;
                }
            }
        }
    }
}

static u8* nearestScaleRGBA(const u8 *src, int srcW, int srcH, int dstW, int dstH)
{
    u8 *dst = (u8*)malloc(dstW * dstH * 4);
    if (!dst) return NULL;

    for (int y = 0; y < dstH; y++)
    {
        int sy = (y * srcH) / dstH;
        for (int x = 0; x < dstW; x++)
        {
            int sx = (x * srcW) / dstW;

            const u8 *s = &src[(sy * srcW + sx) * 4];
            u8 *d = &dst[(y * dstW + x) * 4];

            d[0] = s[0];
            d[1] = s[1];
            d[2] = s[2];
            d[3] = s[3];
        }
    }

    return dst;
}

static void pngReadMemory(png_structp png_ptr, png_bytep output, png_size_t bytesToRead)
{
    PNGMemory *memory = (PNGMemory *)png_get_io_ptr(png_ptr);

    if (memory->offset > memory->size ||
        bytesToRead > memory->size - memory->offset)
    {
        png_error(png_ptr, "Not enough embedded PNG data");
        return;
    }

    memcpy(output, memory->data + memory->offset, bytesToRead);
    memory->offset += bytesToRead;
}

static Texture* loadPNGTextureFromMemory(const unsigned char *data, size_t size)
{
    if (!data || size < 8 || png_sig_cmp((png_bytep)data, 0, 8))
        return NULL;

    PNGMemory memory = { data, size, 0 };

    png_structp png_ptr = png_create_read_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    if (!png_ptr)
        return NULL;

    png_infop info_ptr = png_create_info_struct(png_ptr);
    if (!info_ptr)
    {
        png_destroy_read_struct(&png_ptr, NULL, NULL);
        return NULL;
    }

    if (setjmp(png_jmpbuf(png_ptr)))
    {
        png_destroy_read_struct(&png_ptr, &info_ptr, NULL);
        return NULL;
    }

    png_set_read_fn(png_ptr, &memory, pngReadMemory);
    png_read_info(png_ptr, info_ptr);

    png_uint_32 width, height;
    int bit_depth, color_type, interlace_type;
    png_get_IHDR(png_ptr, info_ptr, &width, &height, &bit_depth,
                 &color_type, &interlace_type, NULL, NULL);

    if (bit_depth == 16) png_set_strip_16(png_ptr);
    if (color_type == PNG_COLOR_TYPE_PALETTE) png_set_palette_to_rgb(png_ptr);
    if (color_type == PNG_COLOR_TYPE_GRAY && bit_depth < 8)
        png_set_expand_gray_1_2_4_to_8(png_ptr);
    if (png_get_valid(png_ptr, info_ptr, PNG_INFO_tRNS))
        png_set_tRNS_to_alpha(png_ptr);

    if (color_type == PNG_COLOR_TYPE_RGB ||
        color_type == PNG_COLOR_TYPE_GRAY ||
        color_type == PNG_COLOR_TYPE_PALETTE)
        png_set_filler(png_ptr, 0xFF, PNG_FILLER_AFTER);

    if (color_type == PNG_COLOR_TYPE_GRAY ||
        color_type == PNG_COLOR_TYPE_GRAY_ALPHA)
        png_set_gray_to_rgb(png_ptr);

    png_read_update_info(png_ptr, info_ptr);

    int srcW = (int)width;
    int srcH = (int)height;
    png_size_t rowbytes = png_get_rowbytes(png_ptr, info_ptr);

    u8 *srcPixels = (u8 *)malloc(rowbytes * srcH);
    if (!srcPixels)
    {
        png_destroy_read_struct(&png_ptr, &info_ptr, NULL);
        return NULL;
    }

    png_bytep *rows = (png_bytep *)malloc(sizeof(png_bytep) * srcH);
    if (!rows)
    {
        free(srcPixels);
        png_destroy_read_struct(&png_ptr, &info_ptr, NULL);
        return NULL;
    }

    for (int y = 0; y < srcH; y++)
        rows[y] = srcPixels + y * rowbytes;

    png_read_image(png_ptr, rows);
    png_read_end(png_ptr, NULL);

    free(rows);
    png_destroy_read_struct(&png_ptr, &info_ptr, NULL);

    u8 *scaled = nearestScaleRGBA(srcPixels, srcW, srcH, TEX_W, TEX_H);
    free(srcPixels);

    if (!scaled)
        return NULL;

    Texture *tex = (Texture *)malloc(sizeof(Texture));
    if (!tex)
    {
        free(scaled);
        return NULL;
    }

    tex->width = TEX_W;
    tex->height = TEX_H;

    size_t gxSize = TEX_W * TEX_H * 4;
    tex->data = memalign(32, gxSize);
    if (!tex->data)
    {
        free(scaled);
        free(tex);
        return NULL;
    }

    memset(tex->data, 0, gxSize);
    convertRGBA8ToGX(scaled, TEX_W, TEX_H, (u8 *)tex->data);
    free(scaled);

    DCFlushRange(tex->data, gxSize);

    GX_InitTexObj(&tex->texObj, tex->data, TEX_W, TEX_H, GX_TF_RGBA8,
                  GX_CLAMP, GX_CLAMP, GX_FALSE);
    GX_InitTexObjLOD(&tex->texObj, GX_NEAR, GX_NEAR,
                     0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);

    return tex;
}

Texture* loadEmbeddedTexture(const char *name)
{
    const EmbeddedAsset *asset = findEmbeddedAsset(name);

    if (!asset)
        asset = findEmbeddedAsset("Unknown.png");

    if (!asset)
        return NULL;

    return loadPNGTextureFromMemory(asset->data, asset->size);
}

void freeTexture(Texture *tex)
{
    if (!tex) return;
    if (tex->data) free(tex->data);
    free(tex);
}

void initVideo()
{
    VIDEO_Init();
    WPAD_Init();

    WPAD_SetDataFormat(WPAD_CHAN_0, WPAD_FMT_BTNS_ACC_IR);
    WPAD_SetVRes(WPAD_CHAN_0, SCREEN_W, SCREEN_H);

    rmode = VIDEO_GetPreferredMode(NULL);

    xfb[0] = MEM_K0_TO_K1(SYS_AllocateFramebuffer(rmode));
    xfb[1] = MEM_K0_TO_K1(SYS_AllocateFramebuffer(rmode));

    console_init(xfb[0], 20, 20, rmode->fbWidth, rmode->xfbHeight,
                 rmode->fbWidth * VI_DISPLAY_PIX_SZ);

    VIDEO_Configure(rmode);
    VIDEO_SetNextFramebuffer(xfb[fb]);
    VIDEO_SetBlack(FALSE);
    VIDEO_Flush();
    VIDEO_WaitVSync();
    if (rmode->viTVMode & VI_NON_INTERLACE)
        VIDEO_WaitVSync();
}

void initGX()
{
    gp_fifo = memalign(32, 256 * 1024);
    memset(gp_fifo, 0, 256 * 1024);

    GX_Init(gp_fifo, 256 * 1024);

    GX_SetCopyClear((GXColor){0, 0, 0, 0xFF}, 0x00FFFFFF);
    GX_SetViewport(0, 0, rmode->fbWidth, rmode->efbHeight, 0, 1);
    GX_SetScissor(0, 0, rmode->fbWidth, rmode->efbHeight);
    GX_SetDispCopyYScale((f32)rmode->xfbHeight / (f32)rmode->efbHeight);
    GX_SetDispCopySrc(0, 0, rmode->fbWidth, rmode->efbHeight);
    GX_SetDispCopyDst(rmode->fbWidth, rmode->xfbHeight);
    GX_SetCopyFilter(rmode->aa, rmode->sample_pattern, GX_TRUE, rmode->vfilter);
    GX_SetFieldMode(rmode->field_rendering, ((rmode->viHeight == 2 * rmode->xfbHeight) ? GX_ENABLE : GX_DISABLE));

    if (rmode->aa)
        GX_SetPixelFmt(GX_PF_RGB565_Z16, GX_ZC_LINEAR);
    else
        GX_SetPixelFmt(GX_PF_RGB8_Z24, GX_ZC_LINEAR);

    GX_SetCullMode(GX_CULL_NONE);
    GX_CopyDisp(xfb[fb], GX_TRUE);
    GX_SetDispCopyGamma(GX_GM_1_0);

    // 2D orthographic projection: top-left = (0,0)
    guOrtho(projection, 0, SCREEN_H, 0, SCREEN_W, -1.0f, 1.0f);
    GX_LoadProjectionMtx(projection, GX_ORTHOGRAPHIC);

    guMtxIdentity(view);
    GX_LoadPosMtxImm(view, GX_PNMTX0);

    GX_ClearVtxDesc();
    GX_SetVtxDesc(GX_VA_POS, GX_DIRECT);
    GX_SetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GX_SetVtxDesc(GX_VA_TEX0, GX_DIRECT);

    GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS,  GX_POS_XYZ, GX_F32, 0);
    GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST,  GX_F32, 0);

    GX_ClearVtxDesc();
    GX_SetVtxDesc(GX_VA_POS, GX_DIRECT);
    GX_SetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GX_SetVtxDesc(GX_VA_TEX0, GX_DIRECT);

    GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS,  GX_POS_XYZ, GX_F32, 0);
    GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST,  GX_F32, 0);

    /* one color channel, one texgen, one tev stage */
    GX_SetNumChans(1);
    GX_SetNumTexGens(1);
    GX_SetNumTevStages(1);

    /* use vertex color directly */
    GX_SetChanCtrl(
        GX_COLOR0A0,
        GX_DISABLE,          // lighting off
        GX_SRC_VTX,          // amb source
        GX_SRC_VTX,          // mat source
        GX_LIGHTNULL,
        GX_DF_NONE,
        GX_AF_NONE
    );

    /* texcoord comes from the tex coords you submit */
    GX_SetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);

    /* tev = texture * vertex color */
    GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GX_SetTevColorIn(GX_TEVSTAGE0, GX_CC_TEXC, GX_CC_RASC, GX_CC_ZERO, GX_CC_ZERO);
    GX_SetTevAlphaIn(GX_TEVSTAGE0, GX_CA_TEXA, GX_CA_RASA, GX_CA_ZERO, GX_CA_ZERO);
    GX_SetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GX_SetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);

    GX_SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_NOOP);
    GX_SetColorUpdate(GX_TRUE);
    GX_SetAlphaUpdate(GX_TRUE);
    GX_SetZMode(GX_FALSE, GX_LEQUAL, GX_FALSE);

    GX_InvVtxCache();
    GX_InvalidateTexAll();
}

void beginFrame()
{
    GX_InvalidateTexAll();
    GX_SetViewport(0, 0, rmode->fbWidth, rmode->efbHeight, 0, 1);
    GX_LoadProjectionMtx(projection, GX_ORTHOGRAPHIC);
    GX_LoadPosMtxImm(view, GX_PNMTX0);
}

void endFrame()
{
    GX_DrawDone();
    GX_SetZMode(GX_FALSE, GX_LEQUAL, GX_TRUE);
    GX_CopyDisp(xfb[fb], GX_TRUE);
    VIDEO_SetNextFramebuffer(xfb[fb]);
    VIDEO_Flush();
    VIDEO_WaitVSync();
    fb ^= 1;
}

void drawTexturedQuad(Texture *tex, f32 x, f32 y, f32 w, f32 h)
{
    if (!tex) return;

    GX_LoadTexObj(&tex->texObj, GX_TEXMAP0);

    GX_Begin(GX_QUADS, GX_VTXFMT0, 4);

    GX_Position3f32(x,     y,     0.0f);
    GX_Color4u8(255,255,255,255);
    GX_TexCoord2f32(0.0f, 0.0f);

    GX_Position3f32(x + w, y,     0.0f);
    GX_Color4u8(255,255,255,255);
    GX_TexCoord2f32(1.0f, 0.0f);

    GX_Position3f32(x + w, y + h, 0.0f);
    GX_Color4u8(255,255,255,255);
    GX_TexCoord2f32(1.0f, 1.0f);

    GX_Position3f32(x,     y + h, 0.0f);
    GX_Color4u8(255,255,255,255);
    GX_TexCoord2f32(0.0f, 1.0f);

    GX_End();
}

static void setupTexturedState()
{
    GX_SetVtxDesc(GX_VA_TEX0, GX_DIRECT);

    GX_SetNumChans(1);
    GX_SetNumTexGens(1);
    GX_SetNumTevStages(1);

    GX_SetChanCtrl(
        GX_COLOR0A0,
        GX_DISABLE,
        GX_SRC_VTX,
        GX_SRC_VTX,
        GX_LIGHTNULL,
        GX_DF_NONE,
        GX_AF_NONE
    );

    GX_SetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);

    GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GX_SetTevColorIn(GX_TEVSTAGE0, GX_CC_TEXC, GX_CC_RASC, GX_CC_ZERO, GX_CC_ZERO);
    GX_SetTevAlphaIn(GX_TEVSTAGE0, GX_CA_TEXA, GX_CA_RASA, GX_CA_ZERO, GX_CA_ZERO);
    GX_SetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GX_SetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
}

void drawSolidRect(f32 x, f32 y, f32 w, f32 h, GXColor color)
{
    GX_SetNumTexGens(0);
    GX_SetNumTevStages(1);
    GX_SetVtxDesc(GX_VA_TEX0, GX_NONE);
    GX_SetTevOp(GX_TEVSTAGE0, GX_PASSCLR);

    GX_Begin(GX_QUADS, GX_VTXFMT0, 4);

    GX_Position3f32(x,     y,     0.0f);
    GX_Color4u8(color.r, color.g, color.b, color.a);

    GX_Position3f32(x + w, y,     0.0f);
    GX_Color4u8(color.r, color.g, color.b, color.a);

    GX_Position3f32(x + w, y + h, 0.0f);
    GX_Color4u8(color.r, color.g, color.b, color.a);

    GX_Position3f32(x,     y + h, 0.0f);
    GX_Color4u8(color.r, color.g, color.b, color.a);

    GX_End();

    setupTexturedState();
}

void drawRectOutline(f32 x, f32 y, f32 w, f32 h, f32 thickness, GXColor color)
{
    drawSolidRect(x, y, w, thickness, color);
    drawSolidRect(x, y + h - thickness, w, thickness, color);
    drawSolidRect(x, y, thickness, h, color);
    drawSolidRect(x + w - thickness, y, thickness, h, color);
}
