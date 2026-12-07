// macOS HD movie picture. Sequential AVAssetReader, BGRA, no audio.
// Rebuilt from the start when a caller asks for a frame behind the last one.

#include "Dw/dwHdVideo.h"

#if DW_HD_VIDEO_APPLE

#import <AVFoundation/AVFoundation.h>
#import <CoreMedia/CoreMedia.h>
#import <CoreVideo/CoreVideo.h>

#include <stdlib.h>
#include <string.h>

#include "stdPlatform.h"

static const int kDwHdVideoMaxDim = 8192;

static NSURL* dwHd_url = nil;
static AVAssetReader* dwHd_reader = nil;
static AVAssetReaderTrackOutput* dwHd_output = nil;
static int dwHd_open = 0;
static int dwHd_haveFrame = 0;
static uint32_t dwHd_frameIndex = 0;
static uint32_t dwHd_nextIndex = 0;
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

static int dwHd_StartReader(void)
{
    NSError* err = nil;
    AVURLAsset* asset;
    NSArray<AVAssetTrack*>* tracks;
    AVAssetTrack* track;
    NSDictionary* settings;

    dwHd_ReleaseReader();
    if (!dwHd_url)
        return 0;

    asset = [AVURLAsset URLAssetWithURL:dwHd_url options:nil];
    tracks = [asset tracksWithMediaType:AVMediaTypeVideo];
    if (tracks.count < 1)
    {
        stdPlatform_Printf("OpenJKDF2: DW HD movie has no video track\n");
        return 0;
    }
    track = tracks[0];

    dwHd_reader = [AVAssetReader assetReaderWithAsset:asset error:&err];
    if (!dwHd_reader)
    {
        stdPlatform_Printf("OpenJKDF2: DW HD movie reader failed (%s)\n",
            err ? err.localizedDescription.UTF8String : "no reader");
        return 0;
    }

    settings = @{
        (NSString*)kCVPixelBufferPixelFormatTypeKey : @(kCVPixelFormatType_32BGRA)
    };
    dwHd_output = [AVAssetReaderTrackOutput assetReaderTrackOutputWithTrack:track outputSettings:settings];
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
        return 0;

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
            return 0;
        }
        dwHd_open = 1;
        return 1;
    }
}

extern "C" void dwHdVideo_Close(void)
{
    @autoreleasepool {
        dwHd_ReleaseReader();
        dwHd_url = nil;
        dwHd_open = 0;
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

extern "C" int dwHdVideo_Frame(uint32_t frameIndex, const uint8_t** outBgra, int* outW, int* outH)
{
    @autoreleasepool {
        if (outBgra)
            *outBgra = NULL;
        if (outW)
            *outW = 0;
        if (outH)
            *outH = 0;
        if (!dwHd_open)
            return 0;

        if (dwHd_haveFrame && frameIndex == dwHd_frameIndex)
        {
            if (outBgra)
                *outBgra = dwHd_bgra;
            if (outW)
                *outW = dwHd_w;
            if (outH)
                *outH = dwHd_h;
            return dwHd_bgra != NULL;
        }

        if (dwHd_haveFrame && frameIndex < dwHd_frameIndex)
        {
            if (!dwHd_StartReader())
                return 0;
        }

        while (!dwHd_haveFrame || dwHd_frameIndex < frameIndex)
        {
            if (!dwHd_ReadNext())
                return 0;
        }

        if (outBgra)
            *outBgra = dwHd_bgra;
        if (outW)
            *outW = dwHd_w;
        if (outH)
            *outH = dwHd_h;
        return dwHd_bgra != NULL;
    }
}

#endif // DW_HD_VIDEO_APPLE
