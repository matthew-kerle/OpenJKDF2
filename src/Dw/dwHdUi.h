#ifndef _DWHDUI_H
#define _DWHDUI_H

// DroidWorks HD UI stills and fonts.
//
// A widget image may have a 4x RGBA PNG next to the HD menu plates
// (dwHdMenu_ResolvePath: mods/hd/ui/<basename>.png, then hd/ui/<basename>.png).
// When that file exists, the 8-bit blit is replaced by a hole (palette index 0)
// plus a GL quad in the same letterboxed 640x480 space. Hit-test MASK images
// are never drawn through this path. Missing files leave the 8-bit blit.
//
// Fonts: dwFont_DrawTextHd keeps .laf measurement and, when
// hd/fonts/<laf basename>.ttf exists, queues glyphs for present-pixel
// rasterization. No TTF means the .laf blit.
//
// Jedi Knight / MotS do not call this. The hardware renderer should call
// dwHdUi_EmitImages immediately after dwHdMenu_EmitBackground, and
// dwHdUi_EmitText after the 8-bit menu layer (with the PNG font pass).

#include "Dw/dwHdMenu.h"
#include "Dw/dwRect.h"

#ifdef __cplusplus
extern "C" {
#endif

struct dwImage;
struct dwImageBits;

int dwHdUi_ResolveFontPath(const char* pLafName, char* outPath, int outPathChars);

// Letterbox a 640x480 rectangle into present pixels. Same viewport as the
// HD menu plate (Video_GetMenuViewport).
int dwHdUi_MapRect(int presentW, int presentH,
    int x0, int y0, int x1, int y1,
    flex_t* outX0, flex_t* outY0, flex_t* outX1, flex_t* outY1);

// Visible dest of an image blit, plus UVs into the full PNG. Returns 0 when
// the clipped rect is empty. Matches dwImage's blit clip.
int dwHdUi_ClipBlit(int destX, int destY, int srcW, int srcH,
    int boundsL, int boundsT, int boundsR, int boundsB,
    const dwRect* pClip,
    int* outX0, int* outY0, int* outX1, int* outY1,
    float* outU0, float* outV0, float* outU1, float* outV1);

// 1 when [x0,x1) x [y0,y1) fully contains the HUD 3D view.
int dwHdUi_CoversHudView(int x0, int y0, int x1, int y1, int viewL, int viewT, int viewR, int viewB);

void dwHdUi_NoteImage(struct dwImage* pImage, const char* pFile);
void dwHdUi_ForgetImage(struct dwImage* pImage);

// While active, a blit whose unclipped rect contains the view is left 8-bit
// so a full HUD plate cannot cover the 3D view. An empty view falls back to
// hud.ifc's ViewRect 14 39 609 439.
void dwHdUi_SetHudView(int active, int left, int top, int right, int bottom);

// 1 when the 8-bit blit was replaced (caller must not blit). modulate is the
// vertex color (255 full, lower for the dimmed colormap blit).
int dwHdUi_TryReplaceBlit(struct dwImage* pImage, struct dwImageBits* pDest,
    int x, int y, dwRect* pClip, int modulate);

// Screen-space cursor. 1 when an HD quad was queued; the caller skips the
// software cursor. The quad is drawn above UI text.
int dwHdUi_TryQueueCursor(struct dwImage* pImage, int x, int y, int w, int h);
void dwHdUi_ClearCursor(void);

// Dirty-rect paint. Quads that intersect a dirty rect are dropped unless the
// redraw submits them again, so a partial repaint does not stack duplicates
// and a hidden widget's quad goes away.
void dwHdUi_BeginPaint(void);
void dwHdUi_MarkDirty(int left, int top, int right, int bottom);
void dwHdUi_EndPaint(void);

int dwHdUi_FontHasFace(const char* pFontName);
int dwHdUi_QueueGlyph(const char* pFontName, int codepoint,
    int penX, int penY, int xOff, int yOff, int boxW, int boxH, int lineH,
    uint8_t palIndex, const dwRect* pClip);

#ifdef STD3D_SUPPORTS_HD_ASSETS
int dwHdUi_EmitImages(int presentW, int presentH, dwHdMenu_QuadEmitFn emitQuad, void* userData);
int dwHdUi_EmitText(int presentW, int presentH, dwHdMenu_QuadEmitFn emitQuad, void* userData);
#endif

void dwHdUi_Shutdown(void);

#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
#include "Dw/dwImage.h"

inline void dwHdUi_Blit(dwImage* pImg, dwImageBits* pDest, int x, int y, dwRect* pClip)
{
    if (!pImg)
        return;
    if (!dwHdUi_TryReplaceBlit(pImg, pDest, x, y, pClip, 255))
        pImg->Blit(pDest, x, y, pClip);
}

inline void dwHdUi_BlitColorMap(dwImage* pImg, dwImageBits* pDest, int x, int y, dwRect* pClip)
{
    if (!pImg)
        return;
    if (!dwHdUi_TryReplaceBlit(pImg, pDest, x, y, pClip, 160))
        pImg->BlitColorMap(pDest, x, y, pClip);
}
#endif

#endif // _DWHDUI_H
