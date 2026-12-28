// SPDX-License-Identifier: GPL-3.0-or-later
#include "capture.hpp"
#include "config.hpp"
#include "hn_input.hpp"
#include "net.hpp"
#include "thread.hpp"
#include "utils/logger.h"
#include <mutex>
#include <wups.h>

WUPS_PLUGIN_NAME("HN GamePad Live");
WUPS_PLUGIN_DESCRIPTION("GamePad streaming - conservative diagnostic build");
WUPS_PLUGIN_VERSION("v0.4-alpha");
WUPS_PLUGIN_AUTHOR("Heivoli Network / Funtum (StreamMii)");
WUPS_PLUGIN_LICENSE("GPLv3+");
WUPS_USE_WUT_DEVOPTAB();
WUPS_USE_STORAGE("hn_gamepad_live");

static std::mutex lifecycle;
static bool applicationActive = false;
static bool initialized = false;

namespace StreamMii {
static void stopVideo() {
    gEnabled.store(false);
    if (!initialized) return;
    ShutdownThread();
    ShutdownCapture();
    Net::Shutdown();
    initialized = false;
}
void SetControllerEnabled(bool enable) {
    std::lock_guard<std::mutex> guard(lifecycle);
    if(enable && applicationActive) { HNInput::SetEnabled(true); HNInput::Start(); }
    else { stopVideo(); HNInput::SetEnabled(false); HNInput::Stop(); }
}
void SetEnabled(bool enable) {
    std::lock_guard<std::mutex> guard(lifecycle);
    if (!enable) { stopVideo(); return; }
    if (!applicationActive || !HNInput::IsEnabled() || CaptureFaulted()) return;
    if (initialized) return;
    if (!Net::Init(gIP, gPort)) return;
    InitCapture();
    if (!InitThread()) {
        ShutdownCapture();
        Net::Shutdown();
        return;
    }
    initialized = true;
    gEnabled.store(true);
    DEBUG_FUNCTION_LINE_INFO("Video armed; waiting for stable DRC frames");
}
}
static void stopTitle() {
    std::lock_guard<std::mutex> guard(lifecycle);
    applicationActive = false;
    StreamMii::stopVideo();
    HNInput::SetEnabled(false);
    HNInput::Stop();
}
INITIALIZE_PLUGIN() { StreamMii::InitConfig(); }
DEINITIALIZE_PLUGIN() { stopTitle(); }
ON_APPLICATION_START() {
    stopTitle();
    std::lock_guard<std::mutex> guard(lifecycle);
    applicationActive = true;
    DEBUG_FUNCTION_LINE_INFO("Title started: video and inputs disabled until manually enabled");
}
ON_APPLICATION_REQUESTS_EXIT() { stopTitle(); }
ON_APPLICATION_ENDS() { stopTitle(); }
