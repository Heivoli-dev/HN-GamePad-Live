// Modified for HN GamePad Live (GPL-3.0-or-later); upstream StreamMii by Funtum.
#include "capture.hpp"
#include "hn_input.hpp"
#include "config.hpp"
#include "net.hpp"
#include "thread.hpp"
#include "utils/logger.h"

#include <gx2/display.h>
#include <notifications/notifications.h>
#include <wups.h>


WUPS_PLUGIN_NAME("HN GamePad Live");
WUPS_PLUGIN_DESCRIPTION("GamePad video and input streaming for HN PC");
WUPS_PLUGIN_VERSION("v0.3-alpha");
WUPS_PLUGIN_AUTHOR("Heivoli Network / Funtum (StreamMii)");
WUPS_PLUGIN_LICENSE("GPLv3+");


WUPS_USE_WUT_DEVOPTAB();
WUPS_USE_STORAGE("hn_gamepad_live");

static bool initialized = false;

namespace StreamMii {
    void SetEnabled(bool enabled) {
        if (gEnabled == enabled && initialized == enabled)
            return;

        if (!enabled) {
            gEnabled = false;
            if (initialized) {
                ShutdownThread();
                ShutdownCapture();
                Net::Shutdown();
                initialized = false;
            }

            gEnabled = false;
            return;
        }

        if (initialized) {
            gEnabled = true;
            return;
        }

        if (!Net::Init(gIP, gPort)) {
            gEnabled = false;
            return;
        }

        InitCapture();

        if (!InitThread()) {
            ShutdownThread();
            ShutdownCapture();
            Net::Shutdown();
            gEnabled = false;
            return;
        }

        gEnabled    = true;
        initialized = true;
    }

} // namespace StreamMii


INITIALIZE_PLUGIN() {
    initLogging();

    NotificationModule_InitLibrary();

    StreamMii::InitConfig();

    DEBUG_FUNCTION_LINE("StreamMii initialized");

    if (StreamMii::gAutoStart) {
        StreamMii::SetEnabled(true);
        StreamMii::ShowStreamMiiNotification();
    }

    deinitLogging();
}

DEINITIALIZE_PLUGIN() {
    HNInput::Stop();
    StreamMii::SetEnabled(false);
    StreamMii::sButtonComboInstances.clear();

    NotificationModule_DeInitLibrary();
}

ON_APPLICATION_START() {
    initLogging();
    HNInput::Start();

    DEBUG_FUNCTION_LINE("Application starting");

    if (StreamMii::gEnabled && !initialized) {
        StreamMii::SetEnabled(true);
        StreamMii::ShowStreamMiiNotification();
    } else if (StreamMii::gEnabled && initialized) {
        StreamMii::ShutdownThread();
        StreamMii::ShutdownCapture();
        StreamMii::Net::Shutdown();

        if (!StreamMii::Net::Init(StreamMii::gIP, StreamMii::gPort)) {
            StreamMii::gEnabled = false;
            initialized         = false;
        } else {
            StreamMii::InitCapture();

            if (!StreamMii::InitThread()) {
                StreamMii::ShutdownThread();
                StreamMii::ShutdownCapture();
                StreamMii::Net::Shutdown();

                StreamMii::gEnabled = false;
                initialized         = false;
            } else {
                initialized = true;
            }
        }
    }

    deinitLogging();
}

ON_APPLICATION_ENDS() {
    HNInput::Stop();
    if (initialized) {
        const bool restore = StreamMii::gEnabled;
        StreamMii::SetEnabled(false);
        StreamMii::gEnabled = restore;
    }
    deinitLogging();
}

ON_APPLICATION_REQUESTS_EXIT() {
    HNInput::Stop();
    if (!initialized)
        return;

    DEBUG_FUNCTION_LINE("Application exiting");

    StreamMii::ShutdownThread();

    StreamMii::ShutdownCapture();

    StreamMii::Net::Shutdown();

    initialized = false;
}
