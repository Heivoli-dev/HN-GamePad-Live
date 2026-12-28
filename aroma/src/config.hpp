#pragma once
#include <atomic>
#include <stdint.h>
namespace StreamMii {
    extern std::atomic<bool> gEnabled;
    inline constexpr uint32_t gWidth=320, gHeight=180, gFrameSkip=4, gJPEGQuality=65, gPort=4242;
    inline constexpr char gIP[]="0.0.0.0";
    enum class CompressionMode : uint32_t { LZ4=0, JPEG=1 };
    void InitConfig();
    void SetEnabled(bool enabled);
    void SetControllerEnabled(bool enabled);
}
