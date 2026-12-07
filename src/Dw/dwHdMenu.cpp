// DroidWorks HD menu backgrounds.
//
// Search order, under each data root (install, then working directory, then
// the CD source path — the same bases as the RLE open in dwInits):
//   <root>/mods/hd/ui/<basename>.png   (override; wins when both exist)
//   <root>/hd/ui/<basename>.png
// The basename is the BACKGROUND token's file name without its directory or
// extension. Matching is case-insensitive (fcaseopen). See
// docs/droidworks-hd-menus.md.

#include "Dw/dwHdMenu.h"

#include "Dw/dwImage.h"
#include "Dw/dwInits.h"

#include "stdPlatform.h"

#include <stdio.h>
#include <string.h>

extern "C" {
#include "General/stdBitmap.h"
#include "Main/Main.h"
#include "Platform/std3D.h"
#include "Win95/Video.h"
#include "external/fcaseopen/fcaseopen.h"
}

static stdBitmap* dwHdMenu_pActive = NULL;
static dwImage* dwHdMenu_pBgPlate = NULL;

static const char* dwHdMenu_aRelDirs[] = {
    "mods/hd/ui",
    "hd/ui",
};

static int dwHdMenu_BaseName(const char* pFile, char* pBase, int baseChars)
{
    const char* pName;
    int i;

    if (!pFile || !pFile[0] || !pBase || baseChars < 2)
        return 0;

    pName = pFile;
    for (const char* p = pFile; *p; p++)
    {
        if (*p == '\\' || *p == '/')
            pName = p + 1;
    }
    if (!pName[0])
        return 0;

    i = 0;
    while (pName[i] && pName[i] != '.' && i < baseChars - 1)
    {
        pBase[i] = pName[i];
        i++;
    }
    pBase[i] = '\0';
    return i > 0;
}

// root + "/" + rel + "/" + base + suffix, with '\\' normalized to '/'.
static int dwHdMenu_Join(char* pDst, int dstChars, const char* pRoot, const char* pRel, const char* pBase, const char* pSuffix)
{
    int n = 0;

    if (!pDst || dstChars < 8 || !pRoot || !pRoot[0] || !pRel || !pBase)
        return 0;

    for (const char* p = pRoot; *p; p++)
    {
        if (n >= dstChars - 1)
            return 0;
        pDst[n++] = (*p == '\\') ? '/' : *p;
    }
    if (n > 0 && pDst[n - 1] != '/')
    {
        if (n >= dstChars - 1)
            return 0;
        pDst[n++] = '/';
    }
    for (const char* p = pRel; *p; p++)
    {
        if (n >= dstChars - 1)
            return 0;
        pDst[n++] = (*p == '\\') ? '/' : *p;
    }
    if (n > 0 && pDst[n - 1] != '/')
    {
        if (n >= dstChars - 1)
            return 0;
        pDst[n++] = '/';
    }
    for (const char* p = pBase; *p; p++)
    {
        if (n >= dstChars - 1)
            return 0;
        pDst[n++] = *p;
    }
    if (!pSuffix || !pSuffix[0])
        pSuffix = ".png";
    for (const char* p = pSuffix; *p; p++)
    {
        if (n >= dstChars - 1)
            return 0;
        pDst[n++] = *p;
    }
    pDst[n] = '\0';
    return 1;
}

static int dwHdMenu_TryPath(const char* pRoot, const char* pRel, const char* pBase, const char* pSuffix, char* pOut, int outChars)
{
    char path[512];
    FILE* fp;

    if (!dwHdMenu_Join(path, (int)sizeof(path), pRoot, pRel, pBase, pSuffix))
        return 0;
    fp = fcaseopen(path, "rb");
    if (!fp)
        return 0;
    fclose(fp);
    if (pOut && outChars > 0)
    {
        strncpy(pOut, path, (size_t)outChars - 1);
        pOut[outChars - 1] = '\0';
    }
    return 1;
}

extern "C" int dwHdMenu_ResolvePathIn(const char* pFile, const char* const* pRelDirs, int nDirs,
    const char* pSuffix, char* outPath, int outPathChars)
{
    char base[256];
    const dwString* roots[3];

    if (outPath && outPathChars > 0)
        outPath[0] = '\0';
    if (!pRelDirs || nDirs < 1)
        return 0;
    if (!dwHdMenu_BaseName(pFile, base, (int)sizeof(base)))
        return 0;

    roots[0] = &dwCore_installPath;
    roots[1] = &dwCore_workingDir;
    roots[2] = &dwCore_sourcePath;

    for (int r = 0; r < 3; r++)
    {
        const char* pRoot = roots[r]->pBuffer;
        if (!pRoot || !pRoot[0])
            continue;
        for (int i = 0; i < nDirs; i++)
        {
            if (!pRelDirs[i] || !pRelDirs[i][0])
                continue;
            if (dwHdMenu_TryPath(pRoot, pRelDirs[i], base, pSuffix, outPath, outPathChars))
                return 1;
        }
    }
    return 0;
}

extern "C" int dwHdMenu_ResolvePath(const char* pBackgroundFile, char* outPath, int outPathChars)
{
    return dwHdMenu_ResolvePathIn(pBackgroundFile, dwHdMenu_aRelDirs,
        (int)(sizeof(dwHdMenu_aRelDirs) / sizeof(dwHdMenu_aRelDirs[0])),
        ".png", outPath, outPathChars);
}

extern "C" stdBitmap* dwHdMenu_LoadForBackground(const char* pBackgroundFile)
{
#ifdef STD3D_SUPPORTS_HD_ASSETS
    char path[512];
    stdBitmap* pBmp;

    if (!dwHdMenu_ResolvePath(pBackgroundFile, path, (int)sizeof(path)))
        return NULL;

    pBmp = stdBitmap_NewFromPng(path, 1);
    if (pBmp)
    {
        stdPlatform_Printf("DW HD menu background: %s (%dx%d)\n",
            path, pBmp->pngWidth, pBmp->pngHeight);
    }
    return pBmp;
#else
    (void)pBackgroundFile;
    return NULL;
#endif
}

void dwHdMenu_SetActive(stdBitmap* pBmp, dwImage* pBgPlate)
{
    dwHdMenu_pActive = pBmp;
    dwHdMenu_pBgPlate = pBmp ? pBgPlate : NULL;
}

extern "C" stdBitmap* dwHdMenu_GetActive(void)
{
    return dwHdMenu_pActive;
}

extern "C" void dwHdMenu_ClearActive(stdBitmap* pBmp)
{
    if (pBmp && dwHdMenu_pActive == pBmp)
        dwHdMenu_SetActive(NULL, NULL);
}

void dwHdMenu_UnderlayPunchedPixels(dwImage* pSnap)
{
    void* pSnapPx = NULL;
    void* pBgPx = NULL;
    int snapStride = 0;
    int bgStride = 0;
    int width;
    int height;

    if (!pSnap || !dwHdMenu_pActive || !dwHdMenu_pBgPlate)
        return;
    if (pSnap->desc.bpp != 1 || dwHdMenu_pBgPlate->desc.bpp != 1)
        return;
    if (!pSnap->Lock(&pSnapPx, &snapStride) || !pSnapPx)
        return;
    if (!dwHdMenu_pBgPlate->Lock(&pBgPx, &bgStride) || !pBgPx)
    {
        pSnap->Unlock();
        return;
    }

    width = (int)pSnap->desc.width;
    height = (int)pSnap->desc.height;
    if ((int)dwHdMenu_pBgPlate->desc.width < width)
        width = (int)dwHdMenu_pBgPlate->desc.width;
    if ((int)dwHdMenu_pBgPlate->desc.height < height)
        height = (int)dwHdMenu_pBgPlate->desc.height;

    for (int y = 0; y < height; y++)
    {
        uint8_t* pDst = (uint8_t*)pSnapPx + (size_t)y * (size_t)snapStride;
        uint8_t* pSrc = (uint8_t*)pBgPx + (size_t)y * (size_t)bgStride;
        for (int x = 0; x < width; x++)
        {
            if (pDst[x] == 0)
                pDst[x] = pSrc[x];
        }
    }

    dwHdMenu_pBgPlate->Unlock();
    pSnap->Unlock();
}

#ifdef STD3D_SUPPORTS_HD_ASSETS
extern "C" int dwHdMenu_GetActiveQuad(
    int presentW, int presentH,
    flex_t* outX0, flex_t* outY0, flex_t* outX1, flex_t* outY1,
    flex_t* outU0, flex_t* outV0, flex_t* outU1, flex_t* outV1)
{
    if (!dwHdMenu_pActive || dwHdMenu_pActive->pngWidth <= 0 || dwHdMenu_pActive->pngHeight <= 0)
        return 0;
#ifdef SDL2_RENDER
    Video_CalcPngMenuBackgroundQuad(
        presentW, presentH,
        dwHdMenu_pActive->pngWidth, dwHdMenu_pActive->pngHeight,
        outX0, outY0, outX1, outY1, outU0, outV0, outU1, outV1);
    return 1;
#else
    (void)presentW;
    (void)presentH;
    (void)outX0;
    (void)outY0;
    (void)outX1;
    (void)outY1;
    (void)outU0;
    (void)outV0;
    (void)outU1;
    (void)outV1;
    return 0;
#endif
}

extern "C" int dwHdMenu_EmitBackground(int presentW, int presentH, dwHdMenu_QuadEmitFn emitQuad, void* userData)
{
    flex_t x0, y0, x1, y1, u0, v0, u1, v1;
    uint32_t texId;

    if (!emitQuad || !dwHdMenu_pActive)
        return 0;
    if (!dwHdMenu_pActive->pPngRgbaData || dwHdMenu_pActive->bPngUploadFailed)
        return 0;
    if (Main_bHeadless)
        return 0;
    if (!dwHdMenu_GetActiveQuad(presentW, presentH, &x0, &y0, &x1, &y1, &u0, &v0, &u1, &v1))
        return 0;

    texId = std3D_EnsureBitmapPngLoaded(dwHdMenu_pActive);
    if (!texId)
        return 0;

    emitQuad(texId, x0, y0, x1, y1, u0, v0, u1, v1, 255, 255, 255, 255, userData);
    return 1;
}
#endif
