# DroidWorks HD movies

DroidWorks can play a high-resolution movie next to a `.san` file. The `.san` still supplies the sound, the clock, pause, and the Escape skip. The mp4 is only the picture. If the file is missing or will not open, the movie looks the same as it does today.

Jedi Knight and Mysteries of the Sith are unchanged. This path is DroidWorks only, and the decoder is macOS only. Other builds keep the `.san` picture.

## Where to put the files

Under a DroidWorks data root (the install directory, then the working directory, then the CD source path), in this order:

1. `mods/hd/movies/<basename>.mp4` (this one wins when both exist)
2. `hd/movies/<basename>.mp4`

`<basename>` is the `.san` file name without its directory or extension. Matching ignores case, so `JawaOut.san` finds `jawaout.mp4`. Do not put the mp4 in the game's own `movies` folder, and do not commit movie files to this repo.

Examples:

```
hd/movies/JawaOut.mp4
hd/movies/wstart.mp4
mods/hd/movies/wstart.mp4
```

## How to encode

- Container: `.mp4`
- Video: H.264
- Frame rate: constant 15 fps (the same rate as the `.san`)
- Aspect: 4:3, so the picture sits in the same letterbox as the 640×480 screen. 1920×1440 is a good size.
- Pixel aspect: square
- Store the frames upright. Do not rely on a rotation flag in the file.
- Audio in the mp4 is ignored. Leave it out.

The `.san` frame 0 is a blank priming frame. If the mp4 has the same number of frames, frame N of the mp4 is frame N of the `.san`, including that blank frame.

If the mp4 has exactly one fewer frame, it does not include the blank frame. `Lllogo.san` has 76 frames and `Lllogo.mp4` has 75. In that case `.san` frames 0 and 1 both show mp4 frame 0, and `.san` frame N shows mp4 frame N−1. A request past the last mp4 frame holds the last frame instead of switching back to the `.san` picture.

```
ffmpeg -i source.mov -an -c:v libx264 -pix_fmt yuv420p -r 15 -vsync cfr -vf scale=1920:1440,setsar=1 hd/movies/JawaOut.mp4
```

The opening crawl (`dwGuiOpening` and anything else drawn by `dwMovie`) is still the game's 8-bit text, drawn over the movie. Palette index 0 is clear, so the text sits on the picture instead of on a black plate. Keep the movie 4:3 or that text will not line up with the picture.

## What you should see

On a Mac, with the GL renderer (not the software renderer), a movie that has a sidecar plays the mp4 and the `.san` audio together. Escape, pause, and the timing follow the `.san`, same as before.

The software renderer, the OpenGL 1.1 renderer, and every non-Mac build ignore the mp4 and keep the `.san` picture. A file that fails to open or to decode does the same, and the game logs a line that it is using the `.san` picture.
