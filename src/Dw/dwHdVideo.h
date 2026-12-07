#ifndef _DW_HD_VIDEO_H
#define _DW_HD_VIDEO_H

// Optional HD picture for a DroidWorks .san movie.
//
// The .san stays open for audio, the segment clock, pause, and ESC skip.
// When <data root>/hd/movies/<basename>.mp4 (or mods/hd/movies/...) opens,
// its picture replaces the libsmusher frame. The mp4 audio is ignored. Any
// failure leaves the .san picture in place.
//
// Frame numbers: the .san's frame 0 is a blank priming frame. A sidecar with
// the same frame count is indexed directly (mp4 frame N == .san frame N).
// A sidecar with exactly one fewer frame, such as Lllogo.mp4 (75) next to
// Lllogo.san (76), skipped that blank frame: .san frame 0 and 1 both show
// mp4 frame 0, and .san frame N shows mp4 frame N-1. An index past the last
// mp4 frame holds the last one instead of dropping back to the .san picture.
//
// This header is the C boundary for the ObjC decoder. It includes only
// stdint.h. dwHdVideo.mm must not include engine headers (types.h's
// `typedef int BOOL` clashes with objc.h's `typedef bool BOOL`).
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

// Copy the picture for .san frame frameIndex (lecSmush_frameNum) into a
// tightly packed BGRA buffer owned by the decoder. sanFrameCount is
// smush_num_frames, used for the N vs N-1 mapping described above.
// *outBgra stays valid until the next Frame, Open, or Close. A frame index
// behind the one last returned reopens the reader and scans forward again.
// Returns 0 only when no picture can be produced.
int dwHdVideo_Frame(uint32_t frameIndex, uint32_t sanFrameCount, const uint8_t** outBgra, int* outW, int* outH);

#ifdef __cplusplus
}
#endif

#endif // _DW_HD_VIDEO_H
