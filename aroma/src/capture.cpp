// SPDX-License-Identifier: GPL-3.0-or-later
// Native-size, same-format GPU copy, followed by bounded CPU downsampling.
#include "capture.hpp"
#include "hn_input.hpp"
#include "utils/logger.h"
#include <coreinit/cache.h>
#include <coreinit/time.h>
#include <gx2/event.h>
#include <gx2/mem.h>
#include <gx2/state.h>
#include <memory/mappedmemory.h>
#include <mutex>
#include <cstring>
#include <atomic>

namespace StreamMii {
static std::mutex lock;
static std::atomic<bool> fault{false};
static bool initialized=false;
static GX2Surface staging{};
static constexpr unsigned Width=gWidth, Height=gHeight, Pitch=Width*4, Bytes=Pitch*Height;
static constexpr unsigned Slots=2;
struct Slot { alignas(64) unsigned char pixels[Bytes+64]; bool busy; };
static Slot slots[Slots]{};
static int pending=-1;
static unsigned stable=0, lastW=0, lastH=0, lastFormat=0;
static OSTime lastCapture=0;
static bool warned=false;

bool CaptureFaulted(){ return fault.load(); }
static void clearStaging(){
    // A failed GPU wait leaves ownership unknown. Never reuse/free that allocation.
    if(staging.image && !fault.load()) MEMFreeToMappedMemory(staging.image);
    if(!fault.load()) staging={};
}
void InitCapture(){
    std::lock_guard<std::mutex> guard(lock);
    if(fault.load()) return;
    pending=-1; stable=0; lastW=lastH=lastFormat=0; lastCapture=0; warned=false;
    for(auto &slot: slots) slot.busy=false;
    initialized=true;
}
void ShutdownCapture(){
    std::lock_guard<std::mutex> guard(lock);
    initialized=false; pending=-1; stable=0;
    clearStaging();
    for(auto &slot: slots) slot.busy=false;
}
bool GetLatestFrame(FrameMessage &out){
    std::lock_guard<std::mutex> guard(lock);
    if(!initialized || pending<0) return false;
    const unsigned i=static_cast<unsigned>(pending);
    pending=-1;
    out={}; out.poolIndex=i; out.buffer=slots[i].pixels; out.width=Width;
    out.height=Height; out.pitch=Pitch; out.size=Bytes;
    out.compressionMode=CompressionMode::JPEG;
    return true;
}
void ReleaseFrame(const FrameMessage &frame){
    std::lock_guard<std::mutex> guard(lock);
    if(frame.poolIndex<Slots) slots[frame.poolIndex].busy=false;
}
static bool valid(const GX2ColorBuffer &b){
    const auto &s=b.surface;
    return s.image && s.imageSize && s.width && s.height && s.width<=1920 && s.height<=1080 &&
        s.dim==GX2_SURFACE_DIM_TEXTURE_2D && s.depth==1 && s.mipLevels>=1 &&
        b.viewMip==0 && b.viewFirstSlice==0 && b.viewNumSlices==1 &&
        s.aa==GX2_AA_MODE1X &&
        (s.format==GX2_SURFACE_FORMAT_UNORM_R8_G8_B8_A8 || s.format==GX2_SURFACE_FORMAT_SRGB_R8_G8_B8_A8);
}
static bool prepare(const GX2Surface &source){
    if(staging.image && staging.width==source.width && staging.height==source.height && staging.format==source.format) return true;
    clearStaging();
    staging={};
    staging.dim=GX2_SURFACE_DIM_TEXTURE_2D;
    staging.width=source.width; staging.height=source.height; staging.depth=1; staging.mipLevels=1;
    staging.format=source.format; staging.aa=GX2_AA_MODE1X;
    staging.use=static_cast<GX2SurfaceUse>(GX2_SURFACE_USE_COLOR_BUFFER|GX2_SURFACE_USE_TEXTURE);
    staging.tileMode=GX2_TILE_MODE_LINEAR_ALIGNED;
    GX2CalcSurfaceSizeAndAlignment(&staging);
    if(!staging.alignment || !staging.imageSize || staging.imageSize>16*1024*1024 ||
        staging.pitch<staging.width || uint64_t(staging.pitch)*4*staging.height>staging.imageSize) return false;
    staging.image=MEMAllocFromMappedMemoryForGX2Ex(staging.imageSize,staging.alignment);
    if(!staging.image) return false;
    return true;
}
void CaptureFrame(const GX2ColorBuffer *buffer){
    if(!gEnabled.load() || !HNInput::ClientIPv4() || fault.load() || !buffer) return;
    std::unique_lock<std::mutex> guard(lock,std::try_to_lock);
    if(!guard.owns_lock() || !initialized || !gEnabled.load()) return;
    if(!valid(*buffer)){
        stable=0;
        if(!warned){ DEBUG_FUNCTION_LINE_WARN("Video skipped: unsupported DRC buffer (format=%x AA=%u)", unsigned(buffer->surface.format),unsigned(buffer->surface.aa)); warned=true; }
        return;
    }
    const auto &s=buffer->surface;
    if(s.width!=lastW || s.height!=lastH || unsigned(s.format)!=lastFormat){
        lastW=s.width; lastH=s.height; lastFormat=unsigned(s.format); stable=0; warned=false;
    }
    if(stable<60){ ++stable; return; }
    OSTime now=OSGetTime();
    if(lastCapture && now-lastCapture<static_cast<OSTime>(OSMillisecondsToTicks(67))) return;
    lastCapture=now;
    int i=-1;
    for(unsigned j=0;j<Slots;++j) if(!slots[j].busy){i=int(j);break;}
    if(i<0) return;
    if(!prepare(s)){
        gEnabled.store(false);
        DEBUG_FUNCTION_LINE_ERR("Video disabled: could not allocate a matching staging surface");
        return;
    }
    // Both surfaces have identical dimensions, format and sample count. No scaling in GX2.
    GX2Invalidate(GX2_INVALIDATE_MODE_CPU,staging.image,staging.imageSize);
    GX2CopySurface(&s,0,0,&staging,0,0);
    GX2Invalidate(GX2_INVALIDATE_MODE_COLOR_BUFFER,staging.image,staging.imageSize);
    GX2Flush();
    if(!GX2DrawDone()){
        fault.store(true); gEnabled.store(false);
        DEBUG_FUNCTION_LINE_ERR("GPU wait failed; capture permanently disabled until reboot");
        return;
    }
    DCInvalidateRange(staging.image,staging.imageSize);
    const auto *pixels=static_cast<const unsigned char*>(staging.image);
    auto &slot=slots[i];
    for(unsigned y=0;y<Height;++y){
        const unsigned sy=y*s.height/Height;
        for(unsigned x=0;x<Width;++x){
            const unsigned sx=x*s.width/Width;
            memcpy(slot.pixels+y*Pitch+x*4,pixels+(sy*staging.pitch+sx)*4,4);
        }
    }
    if(pending>=0) slots[pending].busy=false;
    slot.busy=true; pending=i;
}
}
