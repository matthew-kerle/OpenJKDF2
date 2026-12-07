# DroidWorks HD UI stills and fonts

DroidWorks (`-droidworks`) can draw a high-resolution PNG in place of any 8-bit UI image, and a TrueType face in place of a `.laf` bitmap font. Widget positions, hit-testing, and text wrapping stay in the original 640×480 layout. If a sidecar is missing, that image or font is drawn exactly as before. Jedi Knight and Mysteries of the Sith do not use this path.

Menu backgrounds are a separate, full-window plate. See [droidworks-hd-menus.md](droidworks-hd-menus.md). This document is the per-piece art: buttons, HUD chrome, icons, portraits, book pages, workshop frames, dialog panels, and cursors.

Do not commit game art or font binaries to this repository.

## Where to put image files

The lookup is the same one the menu plates use (`dwHdMenu_ResolvePath`). Under each data root (the install directory, then the working directory, then the CD source path), these folders are checked in order:

1. `mods/hd/ui/<basename>.png`
2. `hd/ui/<basename>.png`

`<basename>` is the image file name with the directory and extension removed. Matching is case-insensitive, so `ButtonUp.rle` loads `buttonup.png`. A 4× upscale of the original sprite is the intended size (a 40×20 button is 160×80). The PNG is stretched over the sprite's 640×480 rectangle, not over the whole window.

```
<droidworks data>/
  hd/
    ui/
      buttonup.png
      buttonhot.png
      hudgauge.png
  mods/
    hd/
      ui/
        buttonup.png      # used instead of hd/ui/buttonup.png
```

## How images are drawn

The PNG is RGBA. Alpha 0 is transparent and alpha 255 is solid; the edges are hard (nearest-neighbor filtering, no soft halo). The quad is placed by the same letterbox as the HD menu plate, so a widget at (100, 50) in the 640×480 layout stays on that layout when the window is wider or taller.

When a sidecar exists, the 8-bit blit for that rectangle is replaced with palette index 0. The GL menu shader discards index 0, and the PNG quad — queued in the same order as the blits — shows through the hole. A later 8-bit draw can still paint over that hole. Quads are kept from frame to frame and refreshed when their rectangle is dirtied, so a partial repaint does not stack copies or leave a hidden widget on screen.

Draw hooks are the screen blits: buttons (each state), scroll bars, the `IMAGE` widget (including HUD overlay pieces), pictures, part icons and portraits, inventory icons, reference-book and workshop chrome, dialog panels, briefing art once it is fully revealed, anim frames, and the cursor. The cursor quad is screen-space and is drawn above the text. The software cursor sprite is not copied when the HD cursor exists.

### Masks

`MASK` images are hit-test maps. `dwGuiButton::HitTest` still reads the 8-bit mask. Those images are never replaced, even if a PNG with the same name is present.

### HUD

The live mission screen does not draw a full-window plate over the 3D view. `hud.ifc` declares that view as `ViewRect 14 39 609 439`. While the HUD is drawing, any blit whose rectangle contains that view stays 8-bit. Chrome, gauges, icons, and the cursor are separate quads. If the view rect has not been parsed yet, the same `14 39 609 439` rectangle is used.

This is the same menu pass the software renderer already presents through, and the same two calls the current GL and GL 1.1 menu drawers make: `dwHdUi_EmitImages` just after the HD menu plate, and `dwHdUi_EmitText` just after the 8-bit menu layer. A newer hardware renderer should call those two functions in those same spots. The calls are small on purpose so that renderer can take them without rearranging its scene pass.

The briefing reveal circle (the wipe, not the finished picture) stays 8-bit.

## Fonts

Measurement, wrapping, centering, and the pen advance all use the `.laf` metrics at 640×480. When a TrueType sidecar exists, the glyphs are rasterized with stb_truetype in present-pixel space and queued as textured quads. The `.laf` pixels are not drawn. `dwFont_DrawTextHd` is that path for a left-aligned paragraph; every other `dwFont` draw uses the same per-glyph hook, so labels, buttons, and the HUD console follow it. No sidecar means the `.laf` blit.

Look for the face here, in the same root order as the images:

1. `mods/hd/fonts/<laf basename>.ttf`
2. `hd/fonts/<laf basename>.ttf`
3. `fonts/<laf basename>.ttf`

`<laf basename>` is the font name with the directory and `.laf` removed. `Arial12.laf` loads `arial12.ttf`.

If that file is missing and the name contains `arial`, the same folders are searched for `LiberationSans.ttf` and `LiberationSans-Regular.ttf`. A name containing `times` searches for `LiberationSerif.ttf` and `LiberationSerif-Regular.ttf`. Liberation Sans and Liberation Serif are the faces to use for Arial and Times. They are SIL Open Font License; put them in the data directory under `fonts/` (or name a copy after the `.laf`). They are not part of this repository.

The glyph's baseline sits on the bottom of the `.laf` glyph box, and the em size follows the `.laf` line height, so a line that wrapped at 640×480 still wraps there. The raster is antialiased. Image PNGs stay nearest-filtered.

## What stays the same

- No sidecar, no TTF: today's 8-bit blit and `.laf` text.
- Layout and hit-testing stay at 640×480.
- Jedi Knight and Mysteries of the Sith never enter this code.
