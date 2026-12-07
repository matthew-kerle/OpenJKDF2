// macOS HD movie picture. Sequential AVAssetReader, BGRA, no audio.
//
// No engine headers. types.h does `typedef int BOOL`, which collides with
// objc.h's `typedef bool BOOL` once AVFoundation has been imported. The only
// engine call used here is declared by hand, same as iosAudioSession.m.
// The C API lives in dwHdVideo.h (stdint.h only).

#include "Dw/dwHdVideo.h"

#if DW_HD_VIDEO_APPLE

#import <AVFoundation/AVFoundation.h>
#import <CoreMedia/CoreMedia.h>
#import <CoreVideo/CoreVideo.h>
#import <dispatch/dispatch.h>

#include <stdlib.h>
#include <string.h>

extern "C" int stdPlatform_Printf(const char* fmt, ...);

static const int kDwHdVideoMaxDim = 8192;

static NSURL* dwHd_url = nil;
static AVURLAsset* dwHd_asset = nil;
static AVAssetTrack* dwHd_track = nil;
static AVAssetReader* dwHd_reader = nil;
static AVAssetReaderTrackOutput* dwHd_output = nil;
static int dwHd_open = 0;
static int dwHd_haveFrame = 0;
static uint32_t dwHd_frameIndex = 0;
static uint32_t dwHd_nextIndex = 0;
static uint32_t dwHd_mp4Frames = 0;
static int dwHd_w = 0;
static int dwHd_h = 0;
static uint8_t* dwHd_bgra = NULL;
static size_t dwHd_bgraCap = 0;

static void dwHd_ReleaseReader(void)
{
    dwHd_output = nil;
    dwHd_reader = nil;
    dwHd_haveFrame = 0;
    dwHd_frameIndex = 0;
    dwHd_nextIndex = 0;
}

// tracksWithMediaType: was deprecated in macOS 15. The replacement finishes
// on a queue of its own, so a semaphore turns it back into the open call.
static AVAssetTrack* dwHd_LoadVideoTrack(AVURLAsset* asset, NSError** outErr)
{
#if defined(__MAC_OS_X_VERSION_MAX_ALLOWED) && __MAC_OS_X_VERSION_MAX_ALLOWED >= 150000
    if (@available(macOS 15.0, *)) {
        dispatch_semaphore_t sem = dispatch_semaphore_create(0);
        __block NSArray<AVAssetTrack*>* loaded = nil;
        __block NSError* loadErr = nil;

        [asset loadTracksWithMediaType:AVMediaTypeVideo completionHandler:^(NSArray<AVAssetTrack*>* tracks, NSError* error) {
            loaded = tracks;
            loadErr = error;
            dispatch_semaphore_signal(sem);
        }];
        dispatch_semaphore_wait(sem, DISPATCH_TIME_FOREVER);
        if (outErr)
            *outErr = loadErr;
        return loaded.firstObject;
    }
#endif
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
    NSArray<AVAssetTrack*>* tracks = [asset tracksWithMediaType:AVMediaTypeVideo];
#pragma clang diagnostic pop
    if (outErr)
        *outErr = nil;
    return tracks.firstObject;
}

// Count compressed samples (no BGRA decode) so the N vs N-1 rule uses the
// real frame count, not a duration estimate.
static uint32_t dwHd_CountSamples(AVAsset* asset, AVAssetTrack* track)
{
    NSError* err = nil;
    AVAssetReader* reader = [AVAssetReader assetReaderWithAsset:asset error:&err];
    AVAssetReaderTrackOutput* output;
    uint32_t count = 0;

    if (!reader)
        return 0;
    output = [AVAssetReaderTrackOutput assetReaderTrackOutputWithTrack:track outputSettings:nil];
    output.alwaysCopiesSampleData = NO;
    if (![reader canAddOutput:output])
        return 0;
    [reader addOutput:output];
    if (![reader startReading])
        return 0;

    for (;;) {
        CMSampleBufferRef sample = [output copyNextSampleBuffer];
        if (!sample)
            break;
        CFRelease(sample);
        count++;
        if (count >= 1000000u)
            break;
    }
    return count;
}

// .san frame -> mp4 frame. Equal counts index directly. A sidecar that is
// exactly one frame shorter omitted the blank priming frame.
static uint32_t dwHd_MapFrame(uint32_t sanFrame, uint32_t sanFrameCount)
{
    uint32_t mapped = sanFrame;

    if (dwHd_mp4Frames > 0 && sanFrameCount == dwHd_mp4Frames + 1)
        mapped = (sanFrame == 0) ? 0 : sanFrame - 1;
    if (dwHd_mp4Frames > 0 && mapped >= dwHd_mp4Frames)
        mapped = dwHd_mp4Frames - 1;
    return mapped;
}

static int dwHd_EnsureTrack(void)
{
    NSError* err = nil;
    AVAssetTrack* track;

    if (dwHd_track)
        return 1;
    if (!dwHd_url)
        return 0;

    dwHd_asset = [AVURLAsset URLAssetWithURL:dwHd_url options:nil];
    track = dwHd_LoadVideoTrack(dwHd_asset, &err);
    if (!track)
    {
        stdPlatform_Printf("OpenJKDF2: DW HD movie has no video track (%s)\n",
            err ? err.localizedDescription.UTF8String : "none");
        dwHd_asset = nil;
        return 0;
    }
    dwHd_track = track;
    dwHd_mp4Frames = dwHd_CountSamples(dwHd_asset, track);
    if (dwHd_mp4Frames == 0)
    {
        stdPlatform_Printf("OpenJKDF2: DW HD movie reported no frames\n");
        dwHd_track = nil;
        dwHd_asset = nil;
        return 0;
    }
    return 1;
}

static int dwHd_StartReader(void)
{
    NSError* err = nil;
    NSDictionary* settings;

    dwHd_ReleaseReader();
    if (!dwHd_EnsureTrack())
        return 0;

    dwHd_reader = [AVAssetReader assetReaderWithAsset:dwHd_asset error:&err];
    if (!dwHd_reader)
    {
        stdPlatform_Printf("OpenJKDF2: DW HD movie reader failed (%s)\n",
            err ? err.localizedDescription.UTF8String : "no reader");
        return 0;
    }

    settings = @{
        (NSString*)kCVPixelBufferPixelFormatTypeKey : @(kCVPixelFormatType_32BGRA)
    };
    dwHd_output = [AVAssetReaderTrackOutput assetReaderTrackOutputWithTrack:dwHd_track outputSettings:settings];
    dwHd_output.alwaysCopiesSampleData = NO;
    if (![dwHd_reader canAddOutput:dwHd_output])
    {
        stdPlatform_Printf("OpenJKDF2: DW HD movie reader rejected the BGRA output\n");
        dwHd_ReleaseReader();
        return 0;
    }
    [dwHd_reader addOutput:dwHd_output];
    if (![dwHd_reader startReading])
    {
        stdPlatform_Printf("OpenJKDF2: DW HD movie reader did not start (%s)\n",
            dwHd_reader.error ? dwHd_reader.error.localizedDescription.UTF8String : "startReading");
        dwHd_ReleaseReader();
        return 0;
    }
    return 1;
}

static int dwHd_StoreFrame(CVPixelBufferRef image)
{
    size_t w;
    size_t h;
    size_t stride;
    size_t need;
    const uint8_t* src;
    uint8_t* dst;

    if (!image || CVPixelBufferGetPixelFormatType(image) != kCVPixelFormatType_32BGRA)
        return 0;
    if (CVPixelBufferIsPlanar(image))
        return 0;

    w = CVPixelBufferGetWidth(image);
    h = CVPixelBufferGetHeight(image);
    if (w < 1 || h < 1 || w > (size_t)kDwHdVideoMaxDim || h > (size_t)kDwHdVideoMaxDim)
        return 0;
    if (w > (SIZE_MAX / 4) / h)
        return 0;
    need = w * h * 4;

    if (CVPixelBufferLockBaseAddress(image, kCVPixelBufferLock_ReadOnly) != kCVReturnSuccess)
        return 0;
    src = (const uint8_t*)CVPixelBufferGetBaseAddress(image);
    stride = CVPixelBufferGetBytesPerRow(image);
    if (!src || stride < w * 4)
    {
        CVPixelBufferUnlockBaseAddress(image, kCVPixelBufferLock_ReadOnly);
        return 0;
    }

    if (dwHd_bgraCap < need)
    {
        uint8_t* grown = (uint8_t*)realloc(dwHd_bgra, need);
        if (!grown)
        {
            CVPixelBufferUnlockBaseAddress(image, kCVPixelBufferLock_ReadOnly);
            return 0;
        }
        dwHd_bgra = grown;
        dwHd_bgraCap = need;
    }

    dst = dwHd_bgra;
    for (size_t y = 0; y < h; y++)
        memcpy(dst + y * w * 4, src + y * stride, w * 4);

    CVPixelBufferUnlockBaseAddress(image, kCVPixelBufferLock_ReadOnly);
    dwHd_w = (int)w;
    dwHd_h = (int)h;
    return 1;
}

// Returns 1 on a new frame. Returns 0 at the end or on a decode error.
// On a clean end, dwHd_mp4Frames is tightened to the number of frames read
// so a later request clamps instead of failing the movie.
static int dwHd_ReadNext(void)
{
    CMSampleBufferRef sample;
    CVImageBufferRef image;
    int stored;

    if (!dwHd_reader || !dwHd_output)
        return 0;
    if (dwHd_reader.status == AVAssetReaderStatusFailed || dwHd_reader.status == AVAssetReaderStatusCancelled)
        return 0;

    sample = [dwHd_output copyNextSampleBuffer];
    if (!sample)
    {
        if (dwHd_nextIndex > 0 && (dwHd_mp4Frames == 0 || dwHd_mp4Frames > dwHd_nextIndex))
            dwHd_mp4Frames = dwHd_nextIndex;
        return 0;
    }

    image = CMSampleBufferGetImageBuffer(sample);
    stored = dwHd_StoreFrame(image);
    CFRelease(sample);
    if (!stored)
        return 0;

    dwHd_frameIndex = dwHd_nextIndex;
    dwHd_nextIndex++;
    dwHd_haveFrame = 1;
    return 1;
}

static void dwHd_Publish(const uint8_t** outBgra, int* outW, int* outH)
{
    if (outBgra)
        *outBgra = dwHd_bgra;
    if (outW)
        *outW = dwHd_w;
    if (outH)
        *outH = dwHd_h;
}

extern "C" int dwHdVideo_IsAvailable(void)
{
    return 1;
}

extern "C" int dwHdVideo_Open(const char* pPath)
{
    @autoreleasepool {
        NSString* ns;

        dwHdVideo_Close();
        if (!pPath || !pPath[0])
            return 0;

        ns = [NSString stringWithUTF8String:pPath];
        if (!ns)
            return 0;
        dwHd_url = [NSURL fileURLWithPath:ns];
        if (!dwHd_StartReader())
        {
            dwHd_url = nil;
            dwHd_asset = nil;
            dwHd_track = nil;
            dwHd_mp4Frames = 0;
            return 0;
        }
        dwHd_open = 1;
        stdPlatform_Printf("OpenJKDF2: DW HD movie %u frames\n", dwHd_mp4Frames);
        return 1;
    }
}

extern "C" void dwHdVideo_Close(void)
{
    @autoreleasepool {
        dwHd_ReleaseReader();
        dwHd_track = nil;
        dwHd_asset = nil;
        dwHd_url = nil;
        dwHd_open = 0;
        dwHd_mp4Frames = 0;
        dwHd_w = 0;
        dwHd_h = 0;
        free(dwHd_bgra);
        dwHd_bgra = NULL;
        dwHd_bgraCap = 0;
    }
}

extern "C" int dwHdVideo_IsOpen(void)
{
    return dwHd_open;
}

extern "C" int dwHdVideo_Frame(uint32_t frameIndex, uint32_t sanFrameCount, const uint8_t** outBgra, int* outW, int* outH)
{
    @autoreleasepool {
        uint32_t mapped;

        if (outBgra)
            *outBgra = NULL;
        if (outW)
            *outW = 0;
        if (outH)
            *outH = 0;
        if (!dwHd_open)
            return 0;

        mapped = dwHd_MapFrame(frameIndex, sanFrameCount);

        if (dwHd_haveFrame && mapped == dwHd_frameIndex)
        {
            dwHd_Publish(outBgra, outW, outH);
            return dwHd_bgra != NULL;
        }

        if (dwHd_haveFrame && mapped < dwHd_frameIndex)
        {
            if (!dwHd_StartReader())
                return 0;
        }

        while (!dwHd_haveFrame || dwHd_frameIndex < mapped)
        {
            if (!dwHd_ReadNext())
            {
                // Past the last sample, or a decode error after at least one
                // picture: hold that picture instead of failing the movie.
                if (!dwHd_haveFrame)
                    return 0;
                break;
            }
        }

        dwHd_Publish(outBgra, outW, outH);
        return dwHd_bgra != NULL;
    }
}

#endif // DW_HD_VIDEO_APPLE
