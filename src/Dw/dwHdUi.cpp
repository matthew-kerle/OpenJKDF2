// DroidWorks HD UI stills and fonts. See dwHdUi.h and docs/droidworks-hd-ui.md.
//
// Image PNGs share the menu-plate lookup (dwHdMenu_ResolvePath). They are
// cached here (the GL id lives on the stdBitmap, uploaded at emit time) and
// drawn as letterboxed quads in blit order. The 8-bit dest rect is palette
// index 0 so the low-res sprite does not also show. MASK images are never
// passed to TryReplaceBlit; hit-testing still reads the 8-bit mask.
//
// The quad list is retained across frames. A dirty-rect repaint marks quads
// in that rect stale and the redraw refreshes them in place, so a button
// that is not redrawn keeps its quad and a hidden one drops out.

#include "Dw/dwHdUi.h"

#include "Dw/dwInits.h"

#include "stdPlatform.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern "C" {
#include "Main/Main.h"
#include "Win95/Video.h"
#include "external/fcaseopen/fcaseopen.h"
}

static int dwHdUi_ContainsCi(const char* pHay, const char* pNeedle)
{
    size_t n;

    if (!pHay || !pNeedle || !pNeedle[0])
        return 0;
    n = strlen(pNeedle);
    for (; *pHay; pHay++)
    {
        size_t i = 0;
        while (i < n && pHay[i]
            && tolower((unsigned char)pHay[i]) == tolower((unsigned char)pNeedle[i]))
            i++;
        if (i == n)
            return 1;
    }
    return 0;
}

static int dwHdUi_BaseKey(const char* pFile, char* pKey, int keyChars)
{
    const char* pName;
    int i;

    if (!pFile || !pKey || keyChars < 2)
        return 0;
    pName = pFile;
    for (const char* p = pFile; *p; p++)
    {
        if (*p == '\\' || *p == '/')
            pName = p + 1;
    }
    i = 0;
    while (pName[i] && pName[i] != '.' && i < keyChars - 1)
    {
        pKey[i] = (char)tolower((unsigned char)pName[i]);
        i++;
    }
    pKey[i] = '\0';
    return i > 0;
}

extern "C" int dwHdUi_ResolveFontPath(const char* pLafName, char* outPath, int outPathChars)
{
    static const char* kFontDirs[] = { "mods/hd/fonts", "hd/fonts", "fonts" };
    char base[256];
    char lower[256];
    const char* aliases[4];
    int nAlias = 0;

    if (outPath && outPathChars > 0)
        outPath[0] = '\0';
    if (!dwHdUi_BaseKey(pLafName, base, (int)sizeof(base)))
        return 0;

    if (dwHdMenu_ResolvePathIn(base, kFontDirs, 3, ".ttf", outPath, outPathChars))
        return 1;

    memcpy(lower, base, strlen(base) + 1);

    if (dwHdUi_ContainsCi(lower, "arial"))
    {
        aliases[nAlias++] = "LiberationSans";
        aliases[nAlias++] = "LiberationSans-Regular";
    }
    else if (dwHdUi_ContainsCi(lower, "times"))
    {
        aliases[nAlias++] = "LiberationSerif";
        aliases[nAlias++] = "LiberationSerif-Regular";
    }
    for (int i = 0; i < nAlias; i++)
    {
        if (dwHdMenu_ResolvePathIn(aliases[i], kFontDirs, 3, ".ttf", outPath, outPathChars))
            return 1;
    }
    return 0;
}

extern "C" int dwHdUi_MapRect(int presentW, int presentH,
    int x0, int y0, int x1, int y1,
    flex_t* outX0, flex_t* outY0, flex_t* outX1, flex_t* outY1)
{
    flex_t mx = 0, my = 0, mw = 0, mh = 0;
    flex_t sx, sy;

    Video_GetMenuViewport(presentW, presentH, &mx, &my, &mw, &mh);
    sx = (mw > (flex_t)0.0) ? mw / (flex_t)640.0 : (flex_t)1.0;
    sy = (mh > (flex_t)0.0) ? mh / (flex_t)480.0 : (flex_t)1.0;
    if (outX0) *outX0 = mx + (flex_t)x0 * sx;
    if (outY0) *outY0 = my + (flex_t)y0 * sy;
    if (outX1) *outX1 = mx + (flex_t)x1 * sx;
    if (outY1) *outY1 = my + (flex_t)y1 * sy;
    return 1;
}

extern "C" int dwHdUi_ClipBlit(int destX, int destY, int srcW, int srcH,
    int boundsL, int boundsT, int boundsR, int boundsB,
    const dwRect* pClip,
    int* outX0, int* outY0, int* outX1, int* outY1,
    float* outU0, float* outV0, float* outU1, float* outV1)
{
    int cl = boundsL;
    int ct = boundsT;
    int cr = boundsR;
    int cb = boundsB;
    int destX0, destY0, destX1, destY1;
    int srcX = 0;
    int srcY = 0;

    if (srcW < 1 || srcH < 1)
        return 0;
    if (pClip)
    {
        if ((int)pClip->left > cl) cl = (int)pClip->left;
        if ((int)pClip->top > ct) ct = (int)pClip->top;
        if ((int)pClip->right < cr) cr = (int)pClip->right;
        if ((int)pClip->bottom < cb) cb = (int)pClip->bottom;
    }

    // Same acceptance test as dwImage_ClipBlitRect.
    destX0 = destX;
    destY0 = destY;
    destX1 = destX;
    destY1 = destY;
    if ((cl - srcW <= destX) && (ct - srcH <= destY) && (destX < cr) && (destY < cb))
    {
        destX1 = destX + srcW;
        destY1 = destY + srcH;
        if (destX < cl)
        {
            srcX = cl - destX;
            destX0 = cl;
        }
        if (destY < ct)
        {
            srcY = ct - destY;
            destY0 = ct;
        }
        if (cr < destX1)
            destX1 = cr;
        if (cb < destY1)
            destY1 = cb;
    }
    if (!(destX0 < destX1 && destY0 < destY1))
        return 0;

    if (outX0) *outX0 = destX0;
    if (outY0) *outY0 = destY0;
    if (outX1) *outX1 = destX1;
    if (outY1) *outY1 = destY1;
    if (outU0) *outU0 = (float)srcX / (float)srcW;
    if (outV0) *outV0 = (float)srcY / (float)srcH;
    if (outU1) *outU1 = (float)(srcX + (destX1 - destX0)) / (float)srcW;
    if (outV1) *outV1 = (float)(srcY + (destY1 - destY0)) / (float)srcH;
    return 1;
}

extern "C" int dwHdUi_CoversHudView(int x0, int y0, int x1, int y1, int viewL, int viewT, int viewR, int viewB)
{
    if (viewR <= viewL || viewB <= viewT)
        return 0;
    return x0 <= viewL && y0 <= viewT && x1 >= viewR && y1 >= viewB;
}

#ifdef STD3D_SUPPORTS_HD_ASSETS

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#define STBTT_malloc(size, user) ((void)(user), malloc(size))
#define STBTT_free(ptr, user) ((void)(user), free(ptr))
#include "external/stb/stb_truetype.h"

extern "C" {
#include "Engine/rdColormap.h"
#include "General/stdBitmap.h"
#include "Platform/std3D.h"
#include "globals.h"
}

#include "Dw/dwImageDraw.h"

#define DW_HDUI_NOTES 512
#define DW_HDUI_CACHE 64
#define DW_HDUI_QUADS 768
#define DW_HDUI_GLYPHS 4096
#define DW_HDUI_FACES 16
#define DW_HDUI_GLYPH_TEX 192

struct dwHdUiNote
{
    dwImage* image;
    char path[96];
};

struct dwHdUiCache
{
    char key[64];
    stdBitmap* bmp;
    int negative;
    uint32_t stamp;
    int used;
};

struct dwHdUiQuad
{
    dwImage* image;
    stdBitmap* bmp;
    int originX, originY;
    int x0, y0, x1, y1;
    float u0, v0, u1, v1;
    uint8_t r, g, b;
    uint8_t stale;
    uint8_t used;
};

struct dwHdUiGlyph
{
    int face;
    int codepoint;
    int penX, penY;
    int xOff, yOff, boxW, boxH, lineH;
    int gx0, gy0, gx1, gy1;
    uint8_t r, g, b;
    int cL, cT, cR, cB;
    uint8_t hasClip;
    uint8_t stale;
    uint8_t used;
};

struct dwHdUiFace
{
    char key[64];
    uint8_t* bytes;
    int nbytes;
    stbtt_fontinfo info;
    int ready;
};

struct dwHdUiGlyphTex
{
    int face;
    int codepoint;
    int pixelH;
    stdBitmap* bmp;
    int ix0, iy0, ix1, iy1;
    uint32_t stamp;
    int used;
};

static dwHdUiNote g_notes[DW_HDUI_NOTES];
static dwHdUiCache g_cache[DW_HDUI_CACHE];
static dwHdUiQuad g_quads[DW_HDUI_QUADS];
static int g_nQuads = 0;
static dwHdUiQuad g_cursor;
static dwHdUiGlyph g_glyphs[DW_HDUI_GLYPHS];
static int g_nGlyphs = 0;
static dwHdUiFace g_faces[DW_HDUI_FACES];
static dwHdUiGlyphTex g_glyphTex[DW_HDUI_GLYPH_TEX];
static uint32_t g_stamp = 1;
static int g_hud = 0;
static int g_hudL = 14, g_hudT = 39, g_hudR = 609, g_hudB = 439;

static int dwHdUi_BmpReferenced(stdBitmap* pBmp)
{
    if (!pBmp)
        return 0;
    if (g_cursor.used && g_cursor.bmp == pBmp)
        return 1;
    for (int i = 0; i < g_nQuads; i++)
    {
        if (g_quads[i].used && g_quads[i].bmp == pBmp)
            return 1;
    }
    return 0;
}

static void dwHdUi_CompactQuads(void)
{
    int w = 0;
    for (int i = 0; i < g_nQuads; i++)
    {
        if (!g_quads[i].used)
            continue;
        if (w != i)
            g_quads[w] = g_quads[i];
        w++;
    }
    g_nQuads = w;
}

static void dwHdUi_CompactGlyphs(void)
{
    int w = 0;
    for (int i = 0; i < g_nGlyphs; i++)
    {
        if (!g_glyphs[i].used)
            continue;
        if (w != i)
            g_glyphs[w] = g_glyphs[i];
        w++;
    }
    g_nGlyphs = w;
}

static stdBitmap* dwHdUi_CacheGet(const char* pFile)
{
    char key[64];
    char path[512];
    int freeSlot = -1;
    int oldest = -1;
    stdBitmap* pBmp;

    if (!dwHdUi_BaseKey(pFile, key, (int)sizeof(key)))
        return NULL;

    for (int i = 0; i < DW_HDUI_CACHE; i++)
    {
        if (!g_cache[i].used)
        {
            if (freeSlot < 0)
                freeSlot = i;
            continue;
        }
        if (strcmp(g_cache[i].key, key) == 0)
        {
            g_cache[i].stamp = ++g_stamp;
            return g_cache[i].negative ? NULL : g_cache[i].bmp;
        }
        if (oldest < 0 || g_cache[i].stamp < g_cache[oldest].stamp)
            oldest = i;
    }

    if (freeSlot < 0)
    {
        oldest = -1;
        for (int i = 0; i < DW_HDUI_CACHE; i++)
        {
            if (!g_cache[i].used || dwHdUi_BmpReferenced(g_cache[i].bmp))
                continue;
            if (oldest < 0 || g_cache[i].stamp < g_cache[oldest].stamp)
                oldest = i;
        }
        if (oldest < 0)
            return NULL;
        if (g_cache[oldest].bmp)
            stdBitmap_Free(g_cache[oldest].bmp);
        g_cache[oldest].used = 0;
        g_cache[oldest].bmp = NULL;
        freeSlot = oldest;
    }

    g_cache[freeSlot].used = 1;
    g_cache[freeSlot].stamp = ++g_stamp;
    g_cache[freeSlot].bmp = NULL;
    g_cache[freeSlot].negative = 1;
    memcpy(g_cache[freeSlot].key, key, sizeof(key));

    if (!dwHdMenu_ResolvePath(pFile, path, (int)sizeof(path)))
        return NULL;

    pBmp = stdBitmap_NewFromPng(path, 0);
    if (!pBmp)
        return NULL;
    g_cache[freeSlot].bmp = pBmp;
    g_cache[freeSlot].negative = 0;
    stdPlatform_Printf("DW HD UI: %s (%dx%d)\n", path, pBmp->pngWidth, pBmp->pngHeight);
    return pBmp;
}

static const char* dwHdUi_NotePath(dwImage* pImage)
{
    if (!pImage)
        return NULL;
    for (int i = 0; i < DW_HDUI_NOTES; i++)
    {
        if (g_notes[i].image == pImage)
            return g_notes[i].path;
    }
    return NULL;
}

extern "C" void dwHdUi_NoteImage(dwImage* pImage, const char* pFile)
{
    int freeSlot = -1;

    if (!pImage || !pFile || !pFile[0])
        return;
    for (int i = 0; i < DW_HDUI_NOTES; i++)
    {
        if (g_notes[i].image == pImage)
        {
            strncpy(g_notes[i].path, pFile, sizeof(g_notes[i].path) - 1);
            g_notes[i].path[sizeof(g_notes[i].path) - 1] = '\0';
            return;
        }
        if (!g_notes[i].image && freeSlot < 0)
            freeSlot = i;
    }
    if (freeSlot < 0)
        return;
    g_notes[freeSlot].image = pImage;
    strncpy(g_notes[freeSlot].path, pFile, sizeof(g_notes[freeSlot].path) - 1);
    g_notes[freeSlot].path[sizeof(g_notes[freeSlot].path) - 1] = '\0';
}

extern "C" void dwHdUi_ForgetImage(dwImage* pImage)
{
    if (!pImage)
        return;
    for (int i = 0; i < DW_HDUI_NOTES; i++)
    {
        if (g_notes[i].image == pImage)
            g_notes[i].image = NULL;
    }
    for (int i = 0; i < g_nQuads; i++)
    {
        if (g_quads[i].used && g_quads[i].image == pImage)
            g_quads[i].used = 0;
    }
    if (g_cursor.used && g_cursor.image == pImage)
        g_cursor.used = 0;
    dwHdUi_CompactQuads();
}

extern "C" void dwHdUi_SetHudView(int active, int left, int top, int right, int bottom)
{
    if (!active)
    {
        g_hud = 0;
        return;
    }
    if (right <= left || bottom <= top)
    {
        left = 14;
        top = 39;
        right = 609;
        bottom = 439;
    }
    g_hud = 1;
    g_hudL = left;
    g_hudT = top;
    g_hudR = right;
    g_hudB = bottom;
}

static int dwHdUi_FindQuad(dwImage* pImage, int originX, int originY)
{
    int originSlot = -1;
    for (int i = 0; i < g_nQuads; i++)
    {
        if (!g_quads[i].used)
            continue;
        if (pImage && g_quads[i].image == pImage)
            return i;
        if (g_quads[i].stale && g_quads[i].originX == originX && g_quads[i].originY == originY && originSlot < 0)
            originSlot = i;
    }
    return originSlot;
}

static int dwHdUi_StoreQuad(dwHdUiQuad* pSrc, dwImage* pImage, int originX, int originY)
{
    int slot = dwHdUi_FindQuad(pImage, originX, originY);
    if (slot < 0)
    {
        if (g_nQuads >= DW_HDUI_QUADS)
            return 0;
        slot = g_nQuads++;
    }
    pSrc->image = pImage;
    pSrc->originX = originX;
    pSrc->originY = originY;
    pSrc->stale = 0;
    pSrc->used = 1;
    g_quads[slot] = *pSrc;
    return 1;
}

extern "C" int dwHdUi_TryReplaceBlit(dwImage* pImage, dwImageBits* pDest, int x, int y, dwRect* pClip, int modulate)
{
    const char* pPath;
    stdBitmap* pBmp;
    int x0, y0, x1, y1;
    float u0, v0, u1, v1;
    int srcW, srcH;
    int boundsR, boundsB;
    dwHdUiQuad quad;
    dwRect punch;
    uint8_t mod;

    if (Main_bHeadless || !pImage || !pDest || !pDest->pDesc)
        return 0;
    if (pDest->pDesc->bpp != 1)
        return 0;
    srcW = (int)pImage->desc.width;
    srcH = (int)pImage->desc.height;
    if (srcW < 1 || srcH < 1)
        return 0;
    if (g_hud && dwHdUi_CoversHudView(x, y, x + srcW, y + srcH, g_hudL, g_hudT, g_hudR, g_hudB))
        return 0;

    pPath = dwHdUi_NotePath(pImage);
    if (!pPath)
        return 0;
    pBmp = dwHdUi_CacheGet(pPath);
    if (!pBmp)
        return 0;

    boundsR = (int)pDest->pDesc->width;
    boundsB = (int)pDest->pDesc->height;
    // The quad is the whole sprite (clipped only to the surface). A dirty-rect
    // repaint passes a sliver as pClip; shrinking the quad to that sliver would
    // hide the rest of the image. Punch only the pixels this blit covers.
    if (!dwHdUi_ClipBlit(x, y, srcW, srcH, 0, 0, boundsR, boundsB, NULL,
            &x0, &y0, &x1, &y1, &u0, &v0, &u1, &v1))
        return 0;
    {
        int px0, py0, px1, py1;
        float pu0, pv0, pu1, pv1;
        if (!dwHdUi_ClipBlit(x, y, srcW, srcH, 0, 0, boundsR, boundsB, pClip,
                &px0, &py0, &px1, &py1, &pu0, &pv0, &pu1, &pv1))
            return 0;
        punch.left = (int16_t)px0;
        punch.top = (int16_t)py0;
        punch.right = (int16_t)px1;
        punch.bottom = (int16_t)py1;
    }

    memset(&quad, 0, sizeof(quad));
    quad.bmp = pBmp;
    quad.x0 = x0;
    quad.y0 = y0;
    quad.x1 = x1;
    quad.y1 = y1;
    quad.u0 = u0;
    quad.v0 = v0;
    quad.u1 = u1;
    quad.v1 = v1;
    mod = (modulate < 0) ? 0 : (modulate > 255 ? 255 : (uint8_t)modulate);
    quad.r = quad.g = quad.b = mod;
    if (!dwHdUi_StoreQuad(&quad, pImage, x, y))
        return 0;

    dwImageDraw_FillRect(pDest, &punch, 0, NULL);
    return 1;
}

extern "C" void dwHdUi_ClearCursor(void)
{
    g_cursor.used = 0;
}

extern "C" int dwHdUi_TryQueueCursor(dwImage* pImage, int x, int y, int w, int h)
{
    const char* pPath;
    stdBitmap* pBmp;
    int x0, y0, x1, y1;
    float u0, v0, u1, v1;

    if (Main_bHeadless || !pImage || w < 1 || h < 1)
        return 0;
    pPath = dwHdUi_NotePath(pImage);
    if (!pPath)
        return 0;
    pBmp = dwHdUi_CacheGet(pPath);
    if (!pBmp)
        return 0;
    if (!dwHdUi_ClipBlit(x, y, w, h, 0, 0, 640, 480, NULL, &x0, &y0, &x1, &y1, &u0, &v0, &u1, &v1))
        return 0;

    memset(&g_cursor, 0, sizeof(g_cursor));
    g_cursor.used = 1;
    g_cursor.image = pImage;
    g_cursor.bmp = pBmp;
    g_cursor.originX = x;
    g_cursor.originY = y;
    g_cursor.x0 = x0;
    g_cursor.y0 = y0;
    g_cursor.x1 = x1;
    g_cursor.y1 = y1;
    g_cursor.u0 = u0;
    g_cursor.v0 = v0;
    g_cursor.u1 = u1;
    g_cursor.v1 = v1;
    g_cursor.r = g_cursor.g = g_cursor.b = 255;
    return 1;
}

static int dwHdUi_Overlap(int ax0, int ay0, int ax1, int ay1, int bx0, int by0, int bx1, int by1)
{
    return ax0 < bx1 && bx0 < ax1 && ay0 < by1 && by0 < ay1;
}

extern "C" void dwHdUi_BeginPaint(void)
{
    // MarkDirty flags quads the following repaint must refresh. EndPaint drops
    // any that were not submitted again.
}

extern "C" void dwHdUi_MarkDirty(int left, int top, int right, int bottom)
{
    int all = (left <= 0 && top <= 0 && right >= 640 && bottom >= 480);
    for (int i = 0; i < g_nQuads; i++)
    {
        if (!g_quads[i].used)
            continue;
        if (all || dwHdUi_Overlap(g_quads[i].x0, g_quads[i].y0, g_quads[i].x1, g_quads[i].y1, left, top, right, bottom))
            g_quads[i].stale = 1;
    }
    for (int i = 0; i < g_nGlyphs; i++)
    {
        if (!g_glyphs[i].used)
            continue;
        if (all || dwHdUi_Overlap(g_glyphs[i].gx0, g_glyphs[i].gy0, g_glyphs[i].gx1, g_glyphs[i].gy1, left, top, right, bottom))
            g_glyphs[i].stale = 1;
    }
}

extern "C" void dwHdUi_EndPaint(void)
{
    for (int i = 0; i < g_nQuads; i++)
    {
        if (g_quads[i].stale)
            g_quads[i].used = 0;
    }
    for (int i = 0; i < g_nGlyphs; i++)
    {
        if (g_glyphs[i].stale)
            g_glyphs[i].used = 0;
    }
    dwHdUi_CompactQuads();
    dwHdUi_CompactGlyphs();
}

static dwHdUiFace* dwHdUi_Face(const char* pFontName)
{
    char key[64];
    char path[512];
    FILE* fp;
    long sz;
    int freeSlot = -1;

    if (!dwHdUi_BaseKey(pFontName, key, (int)sizeof(key)))
        return NULL;
    for (int i = 0; i < DW_HDUI_FACES; i++)
    {
        if (!g_faces[i].ready)
        {
            if (freeSlot < 0)
                freeSlot = i;
            continue;
        }
        if (strcmp(g_faces[i].key, key) == 0)
            return (g_faces[i].ready > 0) ? &g_faces[i] : NULL;
    }
    if (freeSlot < 0)
        return NULL;

    memset(&g_faces[freeSlot], 0, sizeof(g_faces[freeSlot]));
    memcpy(g_faces[freeSlot].key, key, sizeof(key));
    g_faces[freeSlot].ready = -1;
    if (!dwHdUi_ResolveFontPath(pFontName, path, (int)sizeof(path)))
        return NULL;

    fp = fcaseopen(path, "rb");
    if (!fp)
        return NULL;
    if (fseek(fp, 0, SEEK_END) != 0)
    {
        fclose(fp);
        return NULL;
    }
    sz = ftell(fp);
    if (sz < 16 || sz > 8 * 1024 * 1024)
    {
        fclose(fp);
        return NULL;
    }
    if (fseek(fp, 0, SEEK_SET) != 0)
    {
        fclose(fp);
        return NULL;
    }
    g_faces[freeSlot].bytes = (uint8_t*)malloc((size_t)sz);
    if (!g_faces[freeSlot].bytes)
    {
        fclose(fp);
        return NULL;
    }
    if (fread(g_faces[freeSlot].bytes, 1, (size_t)sz, fp) != (size_t)sz)
    {
        free(g_faces[freeSlot].bytes);
        g_faces[freeSlot].bytes = NULL;
        fclose(fp);
        return NULL;
    }
    fclose(fp);
    g_faces[freeSlot].nbytes = (int)sz;
    if (!stbtt_InitFont(&g_faces[freeSlot].info, g_faces[freeSlot].bytes, 0))
    {
        free(g_faces[freeSlot].bytes);
        g_faces[freeSlot].bytes = NULL;
        return NULL;
    }
    g_faces[freeSlot].ready = 1;
    stdPlatform_Printf("DW HD font: %s -> %s\n", pFontName, path);
    return &g_faces[freeSlot];
}

extern "C" int dwHdUi_FontHasFace(const char* pFontName)
{
    if (Main_bHeadless || !pFontName || !pFontName[0])
        return 0;
    return dwHdUi_Face(pFontName) != NULL;
}

static void dwHdUi_GlyphColor(uint8_t index, uint8_t* r, uint8_t* g, uint8_t* b)
{
    if (rdColormap_pCurMap)
    {
        *r = rdColormap_pCurMap->colors[index].r;
        *g = rdColormap_pCurMap->colors[index].g;
        *b = rdColormap_pCurMap->colors[index].b;
        return;
    }
    *r = *g = *b = 255;
}

extern "C" int dwHdUi_QueueGlyph(const char* pFontName, int codepoint,
    int penX, int penY, int xOff, int yOff, int boxW, int boxH, int lineH,
    uint8_t palIndex, const dwRect* pClip)
{
    dwHdUiFace* pFace;
    int faceIndex;
    int gx0, gy0, gx1, gy1;
    dwHdUiGlyph* pGlyph;

    if (Main_bHeadless)
        return 0;
    pFace = dwHdUi_Face(pFontName);
    if (!pFace)
        return 0;
    if (lineH < 1)
        lineH = 12;
    if (boxW < 0)
        boxW = 0;
    if (boxH < 0)
        boxH = 0;
    gx0 = penX + xOff;
    gy0 = penY + yOff;
    gx1 = gx0 + (boxW > 0 ? boxW : lineH / 2);
    gy1 = gy0 + (boxH > 0 ? boxH : lineH);
    if (pClip && boxW > 0 && boxH > 0
        && (gx1 <= (int)pClip->left || gx0 >= (int)pClip->right
            || gy1 <= (int)pClip->top || gy0 >= (int)pClip->bottom))
        return 1;
    if (codepoint == ' ' || codepoint == '\t' || codepoint < 32)
        return 1;
    if (g_nGlyphs >= DW_HDUI_GLYPHS)
        return 0;

    faceIndex = (int)(pFace - g_faces);
    pGlyph = &g_glyphs[g_nGlyphs++];
    memset(pGlyph, 0, sizeof(*pGlyph));
    pGlyph->used = 1;
    pGlyph->face = faceIndex;
    pGlyph->codepoint = codepoint;
    pGlyph->penX = penX;
    pGlyph->penY = penY;
    pGlyph->xOff = xOff;
    pGlyph->yOff = yOff;
    pGlyph->boxW = boxW;
    pGlyph->boxH = boxH;
    pGlyph->lineH = lineH;
    pGlyph->gx0 = gx0;
    pGlyph->gy0 = gy0;
    pGlyph->gx1 = gx1;
    pGlyph->gy1 = gy1;
    dwHdUi_GlyphColor(palIndex, &pGlyph->r, &pGlyph->g, &pGlyph->b);
    if (pClip)
    {
        pGlyph->hasClip = 1;
        pGlyph->cL = (int)pClip->left;
        pGlyph->cT = (int)pClip->top;
        pGlyph->cR = (int)pClip->right;
        pGlyph->cB = (int)pClip->bottom;
    }
    return 1;
}

static dwHdUiGlyphTex* dwHdUi_RasterGlyph(int faceIndex, int codepoint, int pixelH)
{
    int freeSlot = -1;
    int oldest = -1;
    stbtt_fontinfo* pInfo;
    float scale;
    int w = 0, h = 0, ix0 = 0, iy0 = 0;
    unsigned char* mono;
    uint8_t* rgba;
    stdBitmap* pBmp;

    if (faceIndex < 0 || faceIndex >= DW_HDUI_FACES || g_faces[faceIndex].ready <= 0)
        return NULL;
    if (pixelH < 4)
        pixelH = 4;
    if (pixelH > 256)
        pixelH = 256;

    for (int i = 0; i < DW_HDUI_GLYPH_TEX; i++)
    {
        if (!g_glyphTex[i].used)
        {
            if (freeSlot < 0)
                freeSlot = i;
            continue;
        }
        if (g_glyphTex[i].face == faceIndex && g_glyphTex[i].codepoint == codepoint && g_glyphTex[i].pixelH == pixelH)
        {
            g_glyphTex[i].stamp = ++g_stamp;
            return &g_glyphTex[i];
        }
        if (oldest < 0 || g_glyphTex[i].stamp < g_glyphTex[oldest].stamp)
            oldest = i;
    }
    if (freeSlot < 0)
    {
        if (oldest < 0)
            return NULL;
        if (g_glyphTex[oldest].bmp)
            stdBitmap_Free(g_glyphTex[oldest].bmp);
        g_glyphTex[oldest].used = 0;
        g_glyphTex[oldest].bmp = NULL;
        freeSlot = oldest;
    }

    pInfo = &g_faces[faceIndex].info;
    scale = stbtt_ScaleForPixelHeight(pInfo, (float)pixelH);
    mono = stbtt_GetCodepointBitmap(pInfo, scale, scale, codepoint, &w, &h, &ix0, &iy0);
    if (!mono || w < 1 || h < 1)
    {
        if (mono)
            stbtt_FreeBitmap(mono, NULL);
        return NULL;
    }
    if (!std_g_pHS || !std_g_pHS->alloc)
    {
        stbtt_FreeBitmap(mono, NULL);
        return NULL;
    }
    rgba = (uint8_t*)STD_ALLOC((size_t)w * (size_t)h * 4);
    pBmp = (stdBitmap*)STD_ALLOC(sizeof(stdBitmap));
    if (!rgba || !pBmp)
    {
        if (rgba)
            STD_FREE(rgba);
        if (pBmp)
            STD_FREE(pBmp);
        stbtt_FreeBitmap(mono, NULL);
        return NULL;
    }
    memset(pBmp, 0, sizeof(*pBmp));
    for (int i = 0; i < w * h; i++)
    {
        rgba[i * 4 + 0] = 255;
        rgba[i * 4 + 1] = 255;
        rgba[i * 4 + 2] = 255;
        rgba[i * 4 + 3] = mono[i];
    }
    stbtt_FreeBitmap(mono, NULL);
    pBmp->pPngRgbaData = rgba;
    pBmp->pngWidth = w;
    pBmp->pngHeight = h;
    pBmp->bPngLinear = 1;

    g_glyphTex[freeSlot].used = 1;
    g_glyphTex[freeSlot].face = faceIndex;
    g_glyphTex[freeSlot].codepoint = codepoint;
    g_glyphTex[freeSlot].pixelH = pixelH;
    g_glyphTex[freeSlot].bmp = pBmp;
    g_glyphTex[freeSlot].ix0 = ix0;
    g_glyphTex[freeSlot].iy0 = iy0;
    g_glyphTex[freeSlot].ix1 = ix0 + w;
    g_glyphTex[freeSlot].iy1 = iy0 + h;
    g_glyphTex[freeSlot].stamp = ++g_stamp;
    return &g_glyphTex[freeSlot];
}

static void dwHdUi_ClipPresent(float* x0, float* y0, float* x1, float* y1,
    float* u0, float* v0, float* u1, float* v1,
    float cx0, float cy0, float cx1, float cy1)
{
    if (*x1 <= *x0 || *y1 <= *y0)
        return;
    if (*x0 < cx0)
    {
        float t = (cx0 - *x0) / (*x1 - *x0);
        *u0 = *u0 + (*u1 - *u0) * t;
        *x0 = cx0;
    }
    if (*x1 > cx1 && *x1 > *x0)
    {
        float t = (*x1 - cx1) / (*x1 - *x0);
        *u1 = *u1 - (*u1 - *u0) * t;
        *x1 = cx1;
    }
    if (*y0 < cy0 && *y1 > *y0)
    {
        float t = (cy0 - *y0) / (*y1 - *y0);
        *v0 = *v0 + (*v1 - *v0) * t;
        *y0 = cy0;
    }
    if (*y1 > cy1 && *y1 > *y0)
    {
        float t = (*y1 - cy1) / (*y1 - *y0);
        *v1 = *v1 - (*v1 - *v0) * t;
        *y1 = cy1;
    }
}

static int dwHdUi_EmitOne(stdBitmap* pBmp, int x0, int y0, int x1, int y1,
    float u0, float v0, float u1, float v1,
    uint8_t r, uint8_t g, uint8_t b,
    int presentW, int presentH, dwHdMenu_QuadEmitFn emitQuad, void* userData)
{
    flex_t px0, py0, px1, py1;
    uint32_t tex;

    if (!pBmp || !emitQuad)
        return 0;
    tex = std3D_EnsureBitmapPngLoaded(pBmp);
    if (!tex)
        return 0;
    if (!dwHdUi_MapRect(presentW, presentH, x0, y0, x1, y1, &px0, &py0, &px1, &py1))
        return 0;
    emitQuad(tex, px0, py0, px1, py1, (flex_t)u0, (flex_t)v0, (flex_t)u1, (flex_t)v1, r, g, b, 255, userData);
    return 1;
}

extern "C" int dwHdUi_EmitImages(int presentW, int presentH, dwHdMenu_QuadEmitFn emitQuad, void* userData)
{
    int n = 0;
    if (Main_bHeadless || !emitQuad)
        return 0;
    for (int i = 0; i < g_nQuads; i++)
    {
        dwHdUiQuad* q = &g_quads[i];
        if (!q->used)
            continue;
        n += dwHdUi_EmitOne(q->bmp, q->x0, q->y0, q->x1, q->y1, q->u0, q->v0, q->u1, q->v1,
            q->r, q->g, q->b, presentW, presentH, emitQuad, userData);
    }
    return n;
}

extern "C" int dwHdUi_EmitText(int presentW, int presentH, dwHdMenu_QuadEmitFn emitQuad, void* userData)
{
    flex_t mx = 0, my = 0, mw = 0, mh = 0;
    float sx, sy;
    int n = 0;

    if (Main_bHeadless || !emitQuad)
        return 0;
    Video_GetMenuViewport(presentW, presentH, &mx, &my, &mw, &mh);
    sx = (mw > (flex_t)0.0) ? (float)(mw / (flex_t)640.0) : 1.0f;
    sy = (mh > (flex_t)0.0) ? (float)(mh / (flex_t)480.0) : 1.0f;

    for (int i = 0; i < g_nGlyphs; i++)
    {
        dwHdUiGlyph* g = &g_glyphs[i];
        dwHdUiGlyphTex* tex;
        int pixelH;
        float baseX, baseY;
        float x0, y0, x1, y1;
        float u0 = 0, v0 = 0, u1 = 1, v1 = 1;
        int boxH;

        if (!g->used)
            continue;
        pixelH = (int)((float)g->lineH * sy + 0.5f);
        tex = dwHdUi_RasterGlyph(g->face, g->codepoint, pixelH);
        if (!tex || !tex->bmp)
            continue;
        boxH = g->boxH > 0 ? g->boxH : g->lineH;
        baseX = (float)mx + (float)(g->penX + g->xOff) * sx;
        baseY = (float)my + (float)(g->penY + g->yOff + boxH) * sy;
        x0 = baseX + (float)tex->ix0;
        y0 = baseY + (float)tex->iy0;
        x1 = baseX + (float)tex->ix1;
        y1 = baseY + (float)tex->iy1;
        if (g->hasClip)
        {
            flex_t cx0, cy0, cx1, cy1;
            dwHdUi_MapRect(presentW, presentH, g->cL, g->cT, g->cR, g->cB, &cx0, &cy0, &cx1, &cy1);
            dwHdUi_ClipPresent(&x0, &y0, &x1, &y1, &u0, &v0, &u1, &v1,
                (float)cx0, (float)cy0, (float)cx1, (float)cy1);
        }
        if (!(x0 < x1 && y0 < y1))
            continue;
        {
            uint32_t id = std3D_EnsureBitmapPngLoaded(tex->bmp);
            if (!id)
                continue;
            emitQuad(id, (flex_t)x0, (flex_t)y0, (flex_t)x1, (flex_t)y1,
                (flex_t)u0, (flex_t)v0, (flex_t)u1, (flex_t)v1,
                g->r, g->g, g->b, 255, userData);
            n++;
        }
    }

    if (g_cursor.used)
    {
        n += dwHdUi_EmitOne(g_cursor.bmp, g_cursor.x0, g_cursor.y0, g_cursor.x1, g_cursor.y1,
            g_cursor.u0, g_cursor.v0, g_cursor.u1, g_cursor.v1,
            255, 255, 255, presentW, presentH, emitQuad, userData);
    }
    return n;
}

extern "C" void dwHdUi_Shutdown(void)
{
    for (int i = 0; i < DW_HDUI_CACHE; i++)
    {
        if (g_cache[i].bmp)
            stdBitmap_Free(g_cache[i].bmp);
        g_cache[i].bmp = NULL;
        g_cache[i].used = 0;
    }
    for (int i = 0; i < DW_HDUI_GLYPH_TEX; i++)
    {
        if (g_glyphTex[i].bmp)
            stdBitmap_Free(g_glyphTex[i].bmp);
        g_glyphTex[i].bmp = NULL;
        g_glyphTex[i].used = 0;
    }
    for (int i = 0; i < DW_HDUI_FACES; i++)
    {
        free(g_faces[i].bytes);
        g_faces[i].bytes = NULL;
        g_faces[i].ready = 0;
    }
    g_nQuads = 0;
    g_nGlyphs = 0;
    g_cursor.used = 0;
    g_hud = 0;
    for (int i = 0; i < DW_HDUI_NOTES; i++)
        g_notes[i].image = NULL;
}

#else // !STD3D_SUPPORTS_HD_ASSETS

extern "C" void dwHdUi_NoteImage(struct dwImage* pImage, const char* pFile)
{
    (void)pImage;
    (void)pFile;
}
extern "C" void dwHdUi_ForgetImage(struct dwImage* pImage)
{
    (void)pImage;
}
extern "C" void dwHdUi_SetHudView(int active, int left, int top, int right, int bottom)
{
    (void)active; (void)left; (void)top; (void)right; (void)bottom;
}
extern "C" int dwHdUi_TryReplaceBlit(struct dwImage* pImage, struct dwImageBits* pDest, int x, int y, dwRect* pClip, int modulate)
{
    (void)pImage; (void)pDest; (void)x; (void)y; (void)pClip; (void)modulate;
    return 0;
}
extern "C" int dwHdUi_TryQueueCursor(struct dwImage* pImage, int x, int y, int w, int h)
{
    (void)pImage; (void)x; (void)y; (void)w; (void)h;
    return 0;
}
extern "C" void dwHdUi_ClearCursor(void) {}
extern "C" void dwHdUi_BeginPaint(void) {}
extern "C" void dwHdUi_MarkDirty(int left, int top, int right, int bottom)
{
    (void)left; (void)top; (void)right; (void)bottom;
}
extern "C" void dwHdUi_EndPaint(void) {}
extern "C" int dwHdUi_FontHasFace(const char* pFontName)
{
    (void)pFontName;
    return 0;
}
extern "C" int dwHdUi_QueueGlyph(const char* pFontName, int codepoint,
    int penX, int penY, int xOff, int yOff, int boxW, int boxH, int lineH,
    uint8_t palIndex, const dwRect* pClip)
{
    (void)pFontName; (void)codepoint; (void)penX; (void)penY;
    (void)xOff; (void)yOff; (void)boxW; (void)boxH; (void)lineH;
    (void)palIndex; (void)pClip;
    return 0;
}
extern "C" void dwHdUi_Shutdown(void) {}

#endif
