// SPDX-License-Identifier: GPL-3.0-or-later
// Independent VPAD capture and TCP bridge. Compatible with HN PC v0.2/v0.3.
#include "hn_input.hpp"
#include "hn_protocol.hpp"
#include <atomic>
#include <mutex>
#include <thread>
#include <cstring>
#include <cerrno>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <fcntl.h>
#include <unistd.h>
#include <coreinit/time.h>
#include <coreinit/thread.h>
#include <vpad/input.h>
#include <wups.h>

namespace HNInput {
static constexpr uint16_t PORT=56709;
static std::atomic<bool> enabled{false},running{false};
static std::atomic<uint32_t> peerIp{0};
static std::mutex sampleLock;
static std::thread worker;
static State latest;

static void sleepMs(unsigned ms){OSSleepTicks(OSMillisecondsToTicks(ms));}
static bool nonblocking(int fd) {
    int flags=fcntl(fd,F_GETFL,0);
    return flags>=0 && fcntl(fd,F_SETFL,flags|O_NONBLOCK)==0;
}
static bool temporary(){return errno==EAGAIN || errno==EWOULDBLOCK || errno==EINTR;}
static bool sendAll(int fd,const std::string &data) {
    size_t pos=0;
    unsigned idle=0;
    while(pos<data.size() && running.load() && enabled.load()){
        int n=send(fd,data.data()+pos,data.size()-pos,0);
        if(n>0){pos+=static_cast<size_t>(n);idle=0;}
        else if(n<0 && temporary() && ++idle<100){sleepMs(2);}
        else return false;
    }
    return pos==data.size();
}
static State snapshot() {
    std::lock_guard<std::mutex> guard(sampleLock);
    return latest;
}
static void serve(int client,uint32_t ip) {
    std::string pending;
    unsigned idle=0;
    char data[256];
    while(running.load() && enabled.load()) {
        int n=recv(client,data,sizeof(data),0);
        if(n==0) break;
        if(n<0) {
            if(!temporary() || ++idle>=1000) break;
            sleepMs(5);
            continue;
        }
        idle=0;
        pending.append(data,static_cast<size_t>(n));
        if(pending.size()>2048) break;
        for(;;) {
            const int size=requestSize(pending);
            if(size<0){peerIp.store(0);return;}
            if(size==0) break;
            pending.erase(0,size);
            if(!sendAll(client,encode(snapshot()))) {peerIp.store(0);return;}
            // Route video only to a client that speaks the input protocol.
            peerIp.store(ip);
        }
    }
    peerIp.store(0);
}
static void listenLoop() {
    while(running.load()){
        if(!enabled.load()){sleepMs(50);continue;}
        int fd=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
        if(fd<0){sleepMs(100);continue;}
        int reuse=1;
        setsockopt(fd,SOL_SOCKET,SO_REUSEADDR,&reuse,sizeof(reuse));
        sockaddr_in local{};
        local.sin_family=AF_INET;
        local.sin_port=htons(PORT);
        local.sin_addr.s_addr=htonl(INADDR_ANY);
        if(!nonblocking(fd) || bind(fd,reinterpret_cast<sockaddr*>(&local),sizeof(local))<0 || listen(fd,1)<0){
            close(fd);sleepMs(100);continue;
        }
        while(running.load() && enabled.load()){
            sockaddr_in peer{};
            socklen_t len=sizeof(peer);
            int client=accept(fd,reinterpret_cast<sockaddr*>(&peer),&len);
            if(client<0){if(!temporary())break;sleepMs(10);continue;}
            if(nonblocking(client))serve(client,peer.sin_addr.s_addr);
            peerIp.store(0);
            close(client);
        }
        close(fd);
    }
    peerIp.store(0);
}
void Start(){
    if(running.exchange(true)) return;
    {std::lock_guard<std::mutex> guard(sampleLock);latest={};}
    try{worker=std::thread(listenLoop);}catch(...){running.store(false);}
}
void Stop(){
    running.store(false);
    if(worker.joinable())worker.join();
    peerIp.store(0);
    std::lock_guard<std::mutex> guard(sampleLock);
    latest={};
}
void SetEnabled(bool value){enabled.store(value);if(!value)peerIp.store(0);}
bool IsEnabled(){return enabled.load();}
uint32_t ClientIPv4(){return peerIp.load();}
static void record(const VPADStatus &sample){
    State state;
    constexpr uint32_t masks[]={
        VPAD_BUTTON_A,VPAD_BUTTON_B,VPAD_BUTTON_X,VPAD_BUTTON_Y,
        VPAD_BUTTON_STICK_L,VPAD_BUTTON_STICK_R,VPAD_BUTTON_L,VPAD_BUTTON_R,
        VPAD_BUTTON_ZL,VPAD_BUTTON_ZR,VPAD_BUTTON_PLUS,VPAD_BUTTON_MINUS,
        VPAD_BUTTON_LEFT,VPAD_BUTTON_UP,VPAD_BUTTON_RIGHT,VPAD_BUTTON_DOWN
    };
    for(unsigned i=0;i<16;++i) if(sample.hold&masks[i])state.buttons|=1u<<i;
    state.axes={sample.leftStick.x,-sample.leftStick.y,sample.rightStick.x,-sample.rightStick.y};
    state.valid=true;
    std::lock_guard<std::mutex> guard(sampleLock);latest=state;
}
static void clear(){std::lock_guard<std::mutex> guard(sampleLock);latest={};}
}

DECL_FUNCTION(int32_t, hn_VPADRead, VPADChan chan, VPADStatus *buffer, uint32_t count, VPADReadError *error) {
    int32_t result=real_hn_VPADRead(chan,buffer,count,error);
    const VPADReadError status=(error && result<=0)?*error:VPAD_READ_SUCCESS;
    if(HNInput::IsEnabled() && HNInput::running.load()){
        if(result>0 && buffer && status==VPAD_READ_SUCCESS)HNInput::record(buffer[0]);
        else if(status==VPAD_READ_INVALID_CONTROLLER || status==VPAD_READ_UNINITIALIZED)HNInput::clear();
    }
    return result;
}
WUPS_MUST_REPLACE(hn_VPADRead,WUPS_LOADER_LIBRARY_VPAD,VPADRead);
