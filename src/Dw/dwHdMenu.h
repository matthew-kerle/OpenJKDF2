#ifndef _DWHDMENU_H
#define _DWHDMENU_H

// DroidWorks HD menu plates. A screen's first BACKGROUND file (for example
// WBACKGROUND.RLE) may have a sidecar PNG under the data root. When that file
// exists it is drawn full-window through the GL menu path; the 8-bit plate is
// left as palette index 0 so it does not cover the PNG. No PNG means the
// original 8-bit blit. Jedi Knight / MotS never call this.

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct stdBitmap;

// Owned stdBitmap, or NULL when no sidecar exists (or HD assets are off).
struct stdBitmap* dwHdMenu_LoadForBackground(const char* pBackgroundFile);

// First existing sidecar path, case-insensitive. Returns 1 and writes outPath.
// Searches mods/hd/ui then hd/ui under each data root.
int dwHdMenu_ResolvePath(const char* pBackgroundFile, char* outPath, int outPathChars);

// Same search, with the caller choosing the relative directories and the
// filename suffix (".png" for stills, ".ttf" for fonts). pFile's basename
// is still the lookup key.
int dwHdMenu_ResolvePathIn(const char* pFile, const char* const* pRelDirs, int nDirs,
    const char* pSuffix, char* outPath, int outPathChars);

struct stdBitmap* dwHdMenu_GetActive(void);
void dwHdMenu_ClearActive(struct stdBitmap* pBmp);

#ifdef STD3D_SUPPORTS_HD_ASSETS
typedef void (*dwHdMenu_QuadEmitFn)(
    uint32_t texId,
    flex_t x0, flex_t y0, flex_t x1, flex_t y1,
    flex_t u0, flex_t v0, flex_t u1, flex_t v1,
    uint8_t r, uint8_t g, uint8_t b, uint8_t a,
    void* userData
);

// Letterboxed placement of the active plate in present-pixel space. Returns 0
// when no plate is active. Same layout as Jedi Knight's HD menu backgrounds.
int dwHdMenu_GetActiveQuad(
    int presentW, int presentH,
    flex_t* outX0, flex_t* outY0, flex_t* outX1, flex_t* outY1,
    flex_t* outU0, flex_t* outV0, flex_t* outU1, flex_t* outV1);

// Emit one RGBA quad. Returns 0 when no DW plate is active (JK menus unchanged).
int dwHdMenu_EmitBackground(int presentW, int presentH, dwHdMenu_QuadEmitFn emitQuad, void* userData);
#endif

#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
struct dwImage;
void dwHdMenu_SetActive(struct stdBitmap* pBmp, dwImage* pBgPlate);
// Copy the 8-bit plate back into palette-index-0 pixels of a screen snapshot,
// so dialogs captured off an HD menu still dim the classic background.
void dwHdMenu_UnderlayPunchedPixels(dwImage* pSnap);
#endif

#endif // _DWHDMENU_H
