#pragma once
#include "frame.hpp"
#include <gx2/surface.h>
namespace StreamMii {
    bool GetLatestFrame(FrameMessage &out);
    void ReleaseFrame(const FrameMessage &frame);
    void InitCapture();
    void ShutdownCapture();
    bool CaptureFaulted();
    void CaptureFrame(const GX2ColorBuffer *buffer);
}
