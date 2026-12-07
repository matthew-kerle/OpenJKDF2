# DroidWorks hardware world and jkgm textures

DroidWorks (`-droidworks`) draws its menus and HUD as an 8-bit plate. The mission view and the workshop droid preview can be drawn with the OpenGL path, which is what makes [jkgm](../src/Platform/GL/jkgm.cpp) PNG replacements show up on those materials. Jedi Knight and Mysteries of the Sith are unchanged: they still follow `r_softwareRenderer` on their own, and this choice runs only inside the DroidWorks startup block.

The software rasterizer remains the default. It paints the world into the 8-bit back buffer from the original paletted materials, and it never uploads GL textures, so a jkgm pack is ignored until hardware is selected.

## How to turn hardware on

The first match wins:

1. **`-dwhw`** (or `/dwhw`) on the command line. Hardware for this launch.
2. **`OPENDROIDWORKS_HW_RENDER`**. `1`, `true`, `yes`, or `on` selects hardware. `0`, `false`, `no`, or `off` forces software, including when a pack is present. Any other value is ignored.
3. **`r_softwareRenderer`** in `openjkdf2_cvars.json` in the working directory (then `persist/openjkdf2_cvars.json`). This is the same cvar Jedi Knight uses. It is `CVARFLAG_LOCAL`, so DroidWorks does not load it from a player profile; put the key in that JSON file. `false` or `0` is hardware. `true` or `1` is software. After startup the cvar is live: the console command `r_softwareRenderer 0` switches the next frame.
4. **A jkgm pack** under `jkgm/materials/` (any subdirectory). Hardware, when nothing above was set.
5. Otherwise software.

The startup log names the choice, for example `DroidWorks world renderer: hardware (jkgm pack)`.

Hardware needs the desktop OpenGL backend, which can draw a 3D view into an offscreen target and composite it under the 8-bit plate. A build without that target (GL 1.1) keeps the CPU rasterizer even if hardware was requested, so the view still appears and jkgm stays off.

## What you should see

Menus stay on the 8-bit plate. An optional HD menu PNG, when that feature is present, is drawn behind the plate the same way as other menu art: palette index 0 is discarded, so the PNG shows through holes in the plate.

In a mission, the world is the OpenGL image in the view rectangle. The HUD is the 8-bit plate on top. The view hole is index 0, so the world shows through and the gauges stay sharp. Death and other palette fades tint the world through the same color-effect uniforms Jedi Knight uses, and the HUD uses the palette those effects already pushed.

In the workshop, the droid preview and the other 3D viewers use the same offscreen image, placed on the widget rectangle. Slot markers stay 8-bit, drawn on top. Part painting still samples the 8-bit buffer, so that pass stays on the CPU rasterizer; the visible droid is the GL image.

## jkgm pack layout

Packs live next to the game data, in the working directory:

```
jkgm/materials/<pack>/metadata.json
jkgm/materials/<pack>/<albedo>.png
```

`<pack>` is any folder name. `metadata.json` is the usual jkgm file: a `materials` array whose entries name an `albedo_map` (and optional emissive / displacement maps) and list what they replace. Lookup tries `replaces_signatures` first (a hash of the original cel), then the path key `replaces[].name` plus the cel index.

DroidWorks does not load every material with the same path Jedi Knight uses. The key in `replaces` has to match `mat_full_fpath` for that material:

| What it is | Key in `replaces` |
| --- | --- |
| Level and model materials loaded with a directory | `mat/<file>.mat` |
| 3DO materials loaded with a directory | `3do/mat/<file>.mat` |
| Workshop and part materials | the bare file name, such as `head.mat` |

Part materials go through `dwMain_MaterialCache_Load`, which loads by the file name only, so the cache key is that basename plus the cel index (`head.mat` and cel 0 is the key `head.mat0`). Level materials keep the directory the loader passed. A signature match does not care about the name; use it when the same cel shows up under more than one path.

Example:

```json
{
  "materials": [
    {
      "albedo_map": "head.png",
      "albedo_factor": [1, 1, 1, 1],
      "replaces": [
        { "name": "head.mat", "cel": 0 },
        { "name": "mat/head.mat", "cel": 0 }
      ],
      "replaces_signatures": []
    }
  ]
}
```

Paths inside the JSON are relative to the pack directory. Do not commit game art or PNGs to this repository.

## What is not covered here

There is no DroidWorks game data in this tree, so mission rendering, the workshop preview, HUD alignment, and real jkgm PNGs were not run. The selection rules above have a small test (`dwRendererSelect_test`). A Mac run should confirm the view lines up with the HUD hole, that workshop markers still sit on the droid, and that a known PNG actually replaces the named material.
