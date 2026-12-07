# DroidWorks HD menu backgrounds

Menu screens in DroidWorks (`-droidworks`) can replace their 8-bit `BACKGROUND` plate with a high-resolution PNG. Buttons, labels, and hit-testing stay in the original 640×480 layout and draw on top of that image. If the PNG is absent, the menu is unchanged. Jedi Knight and Mysteries of the Sith do not use this path.

The live mission screen keeps its 8-bit HUD, so a full-window plate does not cover the 3D view.

## Where to put the files

The data root is the DroidWorks install directory (the folder that holds the `.GOB` files). The working directory is checked next, then the CD source path.

Under each root, these two folders are checked, in order:

1. `mods/hd/ui/<basename>.png` — optional override
2. `hd/ui/<basename>.png` — the usual place

`<basename>` is the `BACKGROUND` file name with the directory and extension removed. The match is case-insensitive, so `BACKGROUND WBACKGROUND.RLE` loads `wbackground.png`.

```
<droidworks data>/
  dwCD.GOB
  hd/
    ui/
      wbackground.png
  mods/
    hd/
      ui/
        wbackground.png    # used instead of hd/ui/wbackground.png
```

Only the screen's first `BACKGROUND` line selects the sidecar. Later `BACKGROUND` lines still composite into the 8-bit plate, and that whole plate is hidden while the PNG is active. The PNG should be the full-screen menu art. A 4× upscale of the original 640×480 plate is 2560×1920.

## How it is drawn

The PNG is drawn through the OpenGL menu path, scaled to fit the window with its aspect ratio kept (letterboxed, the same placement Jedi Knight uses for HD menu backgrounds). Widget layout and hit-testing stay in 640×480.

The 8-bit background is not copied into the menu buffer. Those pixels are palette index 0, which the menu shader discards, so the PNG shows through. Widgets are drawn into the 8-bit buffer on top.

Dialogs that capture the screen (load/save, the mission briefing) copy the original 8-bit plate back under those holes before the snapshot is dimmed, so the classic backdrop remains.

RGB and RGBA PNGs both work. Do not commit game art to this repository.
