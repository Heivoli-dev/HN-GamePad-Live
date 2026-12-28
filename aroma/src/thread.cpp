// SPDX-License-Identifier: GPL-3.0-or-later
#include "thread.hpp"
#include "capture.hpp"
#include "config.hpp"
#include "net.hpp"
#include "utils/logger.h"
#include <turbojpeg.h>
#include <coreinit/thread.h>
#include <coreinit/time.h>
#include <atomic>
#include <malloc.h>
#include <cstdlib>

namespace StreamMii {
static constexpr unsigned StackSize=64*1024;
static OSThread *worker=nullptr;
static unsigned char *stack=nullptr, *jpeg=nullptr;
static unsigned long capacity=0;
static tjhandle encoder=nullptr;
static std::atomic<bool> running{false};

static void cleanup(){
    if(encoder) tjDestroy(encoder);
    free(jpeg); free(stack); free(worker);
    encoder=nullptr; jpeg=nullptr; stack=nullptr; worker=nullptr; capacity=0;
}
static int entry(int,const char**){
    while(running.load()){
        FrameMessage f{};
        if(!GetLatestFrame(f)){ OSSleepTicks(OSMillisecondsToTicks(3)); continue; }
        unsigned char *dst=jpeg;
        unsigned long bytes=capacity;
        if(gEnabled.load() && tjCompress2(encoder,static_cast<unsigned char*>(f.buffer),f.width,f.pitch,f.height,TJPF_RGBX,&dst,&bytes,TJSAMP_420,gJPEGQuality,TJFLAG_FASTDCT|TJFLAG_NOREALLOC)==0 &&
           dst==jpeg && bytes && bytes<=capacity && bytes<=UINT32_MAX)
            Net::SendFrame(jpeg,static_cast<uint32_t>(bytes),f.size,f.width,f.height,f.pitch,Net::Compression::JPEG,true,0);
        ReleaseFrame(f);
    }
    return 0;
}
bool InitThread(){
    if(running.load()) return true;
    encoder=tjInitCompress();
    capacity=tjBufSize(gWidth,gHeight,TJSAMP_420);
    if(!encoder || !capacity || capacity>4*1024*1024){cleanup();return false;}
    jpeg=static_cast<unsigned char*>(malloc(capacity));
    worker=static_cast<OSThread*>(memalign(0x20,sizeof(OSThread)));
    stack=static_cast<unsigned char*>(memalign(0x20,StackSize));
    if(!jpeg || !worker || !stack){cleanup();return false;}
    running.store(true);
    if(!OSCreateThread(worker,entry,0,nullptr,stack+StackSize,StackSize,19,OS_THREAD_ATTRIB_AFFINITY_ANY)){
        running.store(false);cleanup();return false;
    }
    OSSetThreadName(worker,"HN JPEG worker");
    OSResumeThread(worker);
    return true;
}
void ShutdownThread(){
    running.store(false);
    if(worker) OSJoinThread(worker,nullptr);
    cleanup();
}
}
