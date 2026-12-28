// SPDX-License-Identifier: GPL-3.0-or-later
#include "config.hpp"
#include "capture.hpp"
#include "hn_input.hpp"
#include <nn/ac.h>
#include <cstdio>
#include <cstring>
#include <wups.h>
#include <wups/config/WUPSConfigCategory.h>
#include <wups/config/WUPSConfigItemBoolean.h>
#include <wups/config/WUPSConfigItemStub.h>

namespace StreamMii {
std::atomic<bool> gEnabled{false};
static void boolCallback(ConfigItemBoolean *item, bool value) {
    if (strcmp(item->identifier, "input_enabled")==0) {
        SetControllerEnabled(value);
    } else if (strcmp(item->identifier, "enabled")==0) {
        SetEnabled(value);
    }
}
static void onClose() {}
static WUPSConfigAPICallbackStatus onOpen(WUPSConfigCategoryHandle handle) {
    WUPSConfigCategory root(handle);
    root.add(WUPSConfigItemBoolean::Create("input_enabled","Enable controller server",false,HNInput::IsEnabled(),boolCallback));
    root.add(WUPSConfigItemBoolean::Create("enabled","Enable experimental video",false,gEnabled.load(),boolCallback));
    root.add(WUPSConfigItemStub::Create("Input first. Enable video after game loads."));
    root.add(WUPSConfigItemStub::Create("Video resets on every title change."));
    root.add(WUPSConfigItemStub::Create("DRC JPEG 320x180 / max 15 FPS"));
    if (CaptureFaulted()) root.add(WUPSConfigItemStub::Create("GPU capture fault: reboot before retry"));
    uint32_t addr=0;
    nn::ac::GetAssignedAddress(&addr);
    char address[64];
    if(addr) snprintf(address,sizeof(address),"Wii U IP: %u.%u.%u.%u",(addr>>24)&255,(addr>>16)&255,(addr>>8)&255,addr&255);
    else snprintf(address,sizeof(address),"Wii U IP unavailable");
    root.add(WUPSConfigItemStub::Create(address));
    return WUPSCONFIG_API_CALLBACK_RESULT_SUCCESS;
}
void InitConfig() {
    WUPSConfigAPIOptionsV1 options={.name="HN GamePad Live"};
    WUPSConfigAPI_Init(options,onOpen,onClose);
}
}
