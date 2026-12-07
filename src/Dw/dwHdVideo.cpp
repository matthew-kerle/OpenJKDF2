// Shared HD-movie path lookup, plus the non-Apple decoder stub.
// The macOS decoder is dwHdVideo.mm (built only when DW_HD_VIDEO_APPLE is set).

#include "Dw/dwHdVideo.h"

#include "Dw/dwInits.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern "C" {
#include "external/fcaseopen/fcaseopen.h"
}

static const char* dwHdVideo_aRelDirs[] = {
    "mods/hd/movies",
    "hd/movies",
};

static int dwHdVideo_BaseName(const char* pFile, char* pBase, int baseChars)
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

// root + "/" + rel + "/" + base + ".mp4", with '\\' normalized to '/'.
static int dwHdVideo_Join(char* pDst, int dstChars, const char* pRoot, const char* pRel, const char* pBase)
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
    for (const char* p = ".mp4"; *p; p++)
    {
        if (n >= dstChars - 1)
            return 0;
        pDst[n++] = *p;
    }
    pDst[n] = '\0';
    return 1;
}

// fcaseopen accepts either case. On a case-sensitive volume, casepath rewrites
// the path to the name the directory actually stores so AVFoundation can open it.
static int dwHdVideo_Probe(const char* pPath, char* pOut, int outChars)
{
    FILE* fp;
#if !defined(_WIN32)
    char* pReal;
#endif

    if (!pPath || !pOut || outChars < 2)
        return 0;

    fp = fcaseopen(pPath, "rb");
    if (!fp)
        return 0;
    fclose(fp);

#if !defined(_WIN32)
    pReal = (char*)malloc(strlen(pPath) + 16);
    if (pReal && casepath(pPath, pReal))
    {
        strncpy(pOut, pReal, (size_t)outChars - 1);
        pOut[outChars - 1] = '\0';
        free(pReal);
        return 1;
    }
    free(pReal);
#endif

    strncpy(pOut, pPath, (size_t)outChars - 1);
    pOut[outChars - 1] = '\0';
    return 1;
}

extern "C" int dwHdVideo_ResolvePath(const char* pSanPath, char* outPath, int outPathChars)
{
    char base[256];
    char joined[512];
    const dwString* roots[3];

    if (outPath && outPathChars > 0)
        outPath[0] = '\0';
    if (!dwHdVideo_BaseName(pSanPath, base, (int)sizeof(base)))
        return 0;

    roots[0] = &dwCore_installPath;
    roots[1] = &dwCore_workingDir;
    roots[2] = &dwCore_sourcePath;

    for (int r = 0; r < 3; r++)
    {
        const char* pRoot = roots[r]->pBuffer;
        if (!pRoot || !pRoot[0])
            continue;
        for (int i = 0; i < (int)(sizeof(dwHdVideo_aRelDirs) / sizeof(dwHdVideo_aRelDirs[0])); i++)
        {
            if (!dwHdVideo_Join(joined, (int)sizeof(joined), pRoot, dwHdVideo_aRelDirs[i], base))
                continue;
            if (dwHdVideo_Probe(joined, outPath, outPathChars))
                return 1;
        }
    }
    return 0;
}

#if !DW_HD_VIDEO_APPLE

extern "C" int dwHdVideo_IsAvailable(void)
{
    return 0;
}

extern "C" int dwHdVideo_Open(const char* pPath)
{
    (void)pPath;
    return 0;
}

extern "C" void dwHdVideo_Close(void)
{
}

extern "C" int dwHdVideo_IsOpen(void)
{
    return 0;
}

extern "C" int dwHdVideo_Frame(uint32_t frameIndex, uint32_t sanFrameCount, const uint8_t** outBgra, int* outW, int* outH)
{
    (void)frameIndex;
    (void)sanFrameCount;
    if (outBgra)
        *outBgra = NULL;
    if (outW)
        *outW = 0;
    if (outH)
        *outH = 0;
    return 0;
}

#endif
