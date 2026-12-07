#ifndef _DW_HD_VIDEO_H
#define _DW_HD_VIDEO_H

// Optional HD picture for a DroidWorks .san movie.
//
// The .san stays open for audio, the segment clock, pause, and ESC skip.
// When <data root>/hd/movies/<basename>.mp4 (or mods/hd/movies/...) opens,
// its picture replaces the libsmusher frame. Frame N of the mp4 is frame N
// of the .san (constant 15 fps; frame 0 is the blank start frame). The mp4
// audio is ignored. Any failure leaves the .san picture in place.
//
// macOS decodes with AVFoundation (dwHdVideo.mm). Every other build compiles
// the stub in dwHdVideo.cpp, which reports the decoder as not available.

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// 1 when this build can decode an HD sidecar (macOS AVFoundation).
int dwHdVideo_IsAvailable(void);

// Case-insensitive search, same roots and order as the HD menu plates:
//   <install|working|source>/mods/hd/movies/<basename>.mp4
//   <install|working|source>/hd/movies/<basename>.mp4
// pSanPath is the resolved .san path or a bare filename. The basename is the
// file name without its directory or extension. Returns 1 and writes outPath
// when a file opens.
int dwHdVideo_ResolvePath(const char* pSanPath, char* outPath, int outPathChars);

// Open pPath for sequential BGRA output. Returns 1 on success.
// A later open replaces any session already open.
int dwHdVideo_Open(const char* pPath);

void dwHdVideo_Close(void);

// 1 after a successful Open until Close.
int dwHdVideo_IsOpen(void);

// Copy frame frameIndex (0-based, the same index as lecSmush_frameNum) into
// a tightly packed BGRA buffer owned by the decoder. *outBgra stays valid
// until the next Frame, Open, or Close. Reading past the end, or a decode
// error, returns 0. A frame index behind the one last returned reopens the
// reader and scans forward again.
int dwHdVideo_Frame(uint32_t frameIndex, const uint8_t** outBgra, int* outW, int* outH);

#ifdef __cplusplus
}
#endif

#endif // _DW_HD_VIDEO_H
