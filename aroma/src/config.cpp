// Modified for HN GamePad Live: unified menu, automatic receiver, JPEG defaults.
#include "config.hpp"
#include "hn_input.hpp"
#include <nn/ac.h>
#include <wups/config/WUPSConfigItemStub.h>
#include "capture.hpp"
#include "thread.hpp"

#include <forward_list>
#include <notifications/notifications.h>
#include <string.h>
#include <wups.h>
#include <wups/button_combo/api.h>
#include <wups/config/WUPSConfigCategory.h>
#include <wups/config/WUPSConfigItemBoolean.h>
#include <wups/config/WUPSConfigItemButtonCombo.h>
#include <wups/config/WUPSConfigItemIntegerRange.h>
#include <wups/config/WUPSConfigItemMultipleValues.h>
#include <wups/storage.h>

#include "utils/logger.h"


namespace StreamMii {

    bool gEnabled   = false;
    bool gAutoStart = false;

    uint32_t gResolution = 1; // 320x180
    uint32_t gWidth      = 320;
    uint32_t gHeight     = 180;

    uint32_t gFrameSkip = 4; // 15 FPS at 60Hz

    bool gDeltaEnabled = false;

    uint32_t gKeyframeInterval = 60;

    uint32_t gIPFirstOctet  = 192;
    uint32_t gIPSecondOctet = 168;
    uint32_t gIPThirdOctet  = 1;
    uint32_t gIPFourthOctet = 100;

    char gIP[16] = "192.168.1.100";

    uint32_t gPort = 4242;

    bool gResolutionChanged  = false;
    bool gNetworkChanged     = false;
    bool gCompressionChanged = false;

    CaptureTarget gCaptureTarget = CaptureTarget::DRC;

    CompressionMode gCompressionMode = CompressionMode::JPEG;
    uint32_t compression             = 1;

    uint32_t gJPEGQuality = 70;

    std::forward_list<WUPSButtonComboAPI::ButtonCombo> sButtonComboInstances;

    WUPSButtonCombo_ComboHandle gDecreaseResolutionComboHandle;
    WUPSButtonCombo_ComboHandle gIncreaseResolutionComboHandle;
    WUPSButtonCombo_ComboHandle gToggleEnabledComboHandle;

    constexpr WUPSButtonCombo_Buttons DEFAULT_DECREASE_COMBO = WUPS_BUTTON_COMBO_BUTTON_TV | WUPS_BUTTON_COMBO_BUTTON_ZL;

    constexpr WUPSButtonCombo_Buttons DEFAULT_INCREASE_COMBO = WUPS_BUTTON_COMBO_BUTTON_TV | WUPS_BUTTON_COMBO_BUTTON_ZR;

    constexpr WUPSButtonCombo_Buttons DEFAULT_TOGGLE_ENABLED_COMBO = WUPS_BUTTON_COMBO_BUTTON_TV | WUPS_BUTTON_COMBO_BUTTON_R;


    void UpdateIPAddress() {
        snprintf(gIP, sizeof(gIP), "%u.%u.%u.%u", gIPFirstOctet, gIPSecondOctet, gIPThirdOctet, gIPFourthOctet);

        gNetworkChanged = true;
    }

    void ipFirstOctetCallback(ConfigItemIntegerRange *, int32_t value) {
        if (value < 0)
            value = 0;

        if (value > 255)
            value = 255;

        gIPFirstOctet = value;

        WUPSStorageAPI::Store("ip_first_octet", gIPFirstOctet);

        UpdateIPAddress();
    }

    void ipSecondOctetCallback(ConfigItemIntegerRange *, int32_t value) {
        if (value < 0)
            value = 0;

        if (value > 255)
            value = 255;

        gIPSecondOctet = value;

        WUPSStorageAPI::Store("ip_second_octet", gIPSecondOctet);

        UpdateIPAddress();
    }

    void ipThirdOctetCallback(ConfigItemIntegerRange *, int32_t value) {
        if (value < 0)
            value = 0;

        if (value > 255)
            value = 255;

        gIPThirdOctet = value;

        WUPSStorageAPI::Store("ip_third_octet", gIPThirdOctet);

        UpdateIPAddress();
    }

    void ipFourthOctetCallback(ConfigItemIntegerRange *, int32_t value) {
        if (value < 0)
            value = 0;

        if (value > 255)
            value = 255;

        gIPFourthOctet = value;

        WUPSStorageAPI::Store("ip_fourth_octet", gIPFourthOctet);

        UpdateIPAddress();
    }

    void captureTargetCallback(ConfigItemMultipleValues *, uint32_t value) {
        gCaptureTarget = static_cast<CaptureTarget>(value);

        WUPSStorageAPI::Store("capture_target", value);

        DEBUG_FUNCTION_LINE("Capture target changed to %s", gCaptureTarget == CaptureTarget::TV ? "TV" : "DRC");
    }

    void SetResolution(uint32_t value) {
        if (value > 4)
            value = 4;

        gResolution = value;

        switch (value) {
            case 0:
                gWidth  = 160;
                gHeight = 90;
                break;

            case 1:
                gWidth  = 320;
                gHeight = 180;
                break;

            case 2:
                gWidth  = 480;
                gHeight = 270;
                break;

            case 3:
                gWidth  = 640;
                gHeight = 360;
                break;

            case 4:
                gWidth  = 854;
                gHeight = 480;
                break;
        }

        WUPSStorageAPI::Store("resolution", gResolution);

        gResolutionChanged = true;

        DEBUG_FUNCTION_LINE("Resolution changed to %ux%u", gWidth, gHeight);
    }

    void resolutionCallback(ConfigItemMultipleValues *, uint32_t value) {
        SetResolution(value);
    }

    void DecreaseResolutionCallback(WUPSButtonCombo_ControllerTypes, WUPSButtonCombo_ComboHandle, void *) {
        if (gResolution > 0) {
            SetResolution(gResolution - 1);

            char msg[64];
            snprintf(msg, sizeof(msg), "HN GamePad Live: Resolution decreased to %ux%u", gWidth, gHeight);
            NotificationModule_AddInfoNotification(msg);
        } else {
            DEBUG_FUNCTION_LINE("Already at minimum resolution: %ux%u", gWidth, gHeight);
            NotificationModule_AddInfoNotification("HN GamePad Live: Already at minimum resolution");
        }
    }

    void IncreaseResolutionCallback(WUPSButtonCombo_ControllerTypes, WUPSButtonCombo_ComboHandle, void *) {
        if (gResolution < 4) {
            SetResolution(gResolution + 1);

            char msg[64];
            snprintf(msg, sizeof(msg), "HN GamePad Live: Resolution increased to %ux%u", gWidth, gHeight);
            NotificationModule_AddInfoNotification(msg);
        } else {
            DEBUG_FUNCTION_LINE("Already at maximum resolution: %ux%u", gWidth, gHeight);
            NotificationModule_AddInfoNotification("HN GamePad Live: Already at maximum resolution");
        }
    }

    void ShowStreamMiiNotification() {
        if (!gEnabled) {
            NotificationModule_AddInfoNotification("HN GamePad Live: Disabled");
            return;
        }

        char msg[64];

        if (gFrameSkip == 1) {
            snprintf(msg, sizeof(msg), "HN GamePad Live: Enabled | %ux%u | Uncapped", gWidth, gHeight);
        } else {
            uint32_t fps = 60 / gFrameSkip;

            snprintf(msg, sizeof(msg), "HN GamePad Live: Enabled | %ux%u | %u FPS", gWidth, gHeight, fps);
        }

        NotificationModule_AddInfoNotification(msg);
    }

    void ToggleEnabledCallback(WUPSButtonCombo_ControllerTypes, WUPSButtonCombo_ComboHandle, void *) {
        SetEnabled(!gEnabled);

        WUPSStorageAPI::SaveStorage();

        ShowStreamMiiNotification();
    }

    void fpsCallback(ConfigItemMultipleValues *, uint32_t value) {
        gFrameSkip = value;

        WUPSStorageAPI::Store("fps", value);
    }

    void compressionCallback(ConfigItemMultipleValues *, uint32_t value) {
        gCompressionMode = static_cast<CompressionMode>(value);

        WUPSStorageAPI::Store("compression", value);

        gCompressionChanged = true;
    }

    void jpegQualityCallback(ConfigItemIntegerRange *, int32_t value) {
        if (value < 10)
            value = 10;

        if (value > 100)
            value = 100;

        gJPEGQuality = value;

        WUPSStorageAPI::Store("jpeg_quality", gJPEGQuality);
    }


    void buttonComboCallback(ConfigItemButtonCombo *item, uint32_t newValue) {
        DEBUG_FUNCTION_LINE("Button combo changed: %s -> 0x%08X", item->identifier, newValue);
    }


    void boolCallback(ConfigItemBoolean *item, bool value) {
        if (strcmp(item->identifier, "input_enabled") == 0) { HNInput::SetEnabled(value); WUPSStorageAPI::Store(item->identifier, value); return; }
        if (strcmp(item->identifier, "delta") == 0) {
            gDeltaEnabled = value;
        } else if (strcmp(item->identifier, "autostart") == 0) {
            gAutoStart = value;
        } else if (strcmp(item->identifier, "enabled") == 0) {
            SetEnabled(value);
            value = gEnabled;
        }

        WUPSStorageAPI::Store(item->identifier, value);
    }


    void integerCallback(ConfigItemIntegerRange *item, int32_t value) {
        if (strcmp(item->identifier, "keyframe") == 0) {
            gKeyframeInterval = value;
        } else if (strcmp(item->identifier, "port") == 0) {
            gPort           = value;
            gNetworkChanged = true;
        }


        WUPSStorageAPI::Store(item->identifier, value);
    }


    void ConfigMenuClosedCallback() {
        WUPSStorageAPI::SaveStorage();
    }

    WUPSConfigAPICallbackStatus ConfigMenuOpenedCallback(WUPSConfigCategoryHandle rootHandle) {
        WUPSConfigCategory root(rootHandle);

        root.add(WUPSConfigItemBoolean::Create("enabled", "Enable video", false, gEnabled, boolCallback));

        root.add(WUPSConfigItemBoolean::Create("autostart", "Enable video on Console Startup", false, gAutoStart, boolCallback));


        root.add(WUPSConfigItemBoolean::Create("input_enabled", "Enable controller server", true, HNInput::IsEnabled(), boolCallback));
        uint32_t addr = 0;
        nn::ac::GetAssignedAddress(&addr);
        char address[64];
        if (addr) {
            snprintf(address,sizeof(address),"Wii U IP: %u.%u.%u.%u",
              (addr>>24)&255,(addr>>16)&255,(addr>>8)&255,addr&255);
        } else {
            snprintf(address,sizeof(address),"Wii U IP unavailable");
        }
        root.add(WUPSConfigItemStub::Create(address));
        root.add(WUPSConfigItemStub::Create("Video receiver: connected PC (UDP 4242)"));

        // Video Settings
        auto videoCategory = WUPSConfigCategory::Create("Video Settings");

        constexpr WUPSConfigItemMultipleValues::ValuePair captureTargetOptions[] =
                {
                        {0, "TV"},
                        {1, "DRC"}};

        videoCategory.add(WUPSConfigItemMultipleValues::CreateFromValue("capture_target", "Capture Target", 1, static_cast<uint32_t>(gCaptureTarget), captureTargetOptions, captureTargetCallback));

        constexpr WUPSConfigItemMultipleValues::ValuePair resolutions[] =
                {
                        {0, "160x90"},
                        {1, "320x180"},
                        {2, "480x270"},
                        {3, "640x360"},
                        {4, "854x480"}};

        videoCategory.add(WUPSConfigItemMultipleValues::CreateFromValue("resolution", "Resolution", 1, gResolution, resolutions, resolutionCallback));

        constexpr WUPSConfigItemMultipleValues::ValuePair fpsOptions[] =
                {
                        {60, "1 FPS"},
                        {12, "5 FPS"},
                        {6, "10 FPS"},
                        {4, "15 FPS"},
                        {3, "20 FPS"},
                        {2, "30 FPS"},
                        {1, "Uncapped"}};

        videoCategory.add(WUPSConfigItemMultipleValues::CreateFromValue("fps", "Max Frame Rate", 4, gFrameSkip, fpsOptions, fpsCallback));

        videoCategory.add(WUPSConfigItemIntegerRange::Create("jpeg_quality", "JPEG Quality", 70, gJPEGQuality, 10, 100, jpegQualityCallback));
        root.add(std::move(videoCategory));


        // Button Combos
        auto buttonComboCategory = WUPSConfigCategory::Create("Button Combos");

        buttonComboCategory.add(WUPSConfigItemButtonCombo::Create("decrease_resolution_combo", "Decrease Resolution Combo", WUPS_BUTTON_COMBO_BUTTON_TV | WUPS_BUTTON_COMBO_BUTTON_ZL, gDecreaseResolutionComboHandle, buttonComboCallback));

        buttonComboCategory.add(WUPSConfigItemButtonCombo::Create("increase_resolution_combo", "Increase Resolution Combo", WUPS_BUTTON_COMBO_BUTTON_TV | WUPS_BUTTON_COMBO_BUTTON_ZR, gIncreaseResolutionComboHandle, buttonComboCallback));

        buttonComboCategory.add(WUPSConfigItemButtonCombo::Create("toggle_enabled_combo", "Toggle Enabled Combo", WUPS_BUTTON_COMBO_BUTTON_TV | WUPS_BUTTON_COMBO_BUTTON_R, gToggleEnabledComboHandle, buttonComboCallback));

        root.add(std::move(buttonComboCategory));


        return WUPSCONFIG_API_CALLBACK_RESULT_SUCCESS;
    }


    void InitConfig() {
        WUPSConfigAPIOptionsV1 options = {.name = "HN GamePad Live"};


        WUPSStorageAPI::GetOrStoreDefault("autostart", gAutoStart, false);


        bool inputEnabled = true;
        WUPSStorageAPI::GetOrStoreDefault("input_enabled", inputEnabled, true);
        HNInput::SetEnabled(inputEnabled);

        uint32_t captureTarget = 1;
        WUPSStorageAPI::GetOrStoreDefault("capture_target", captureTarget, (uint32_t)1);
        gCaptureTarget = static_cast<CaptureTarget>(captureTarget);
        WUPSStorageAPI::GetOrStoreDefault("resolution", gResolution, (uint32_t)1);
        resolutionCallback(nullptr, gResolution);
        WUPSStorageAPI::GetOrStoreDefault("fps", gFrameSkip, (uint32_t)4);
        gPort = 4242;
        gCompressionMode = CompressionMode::JPEG;

        WUPSStorageAPI::GetOrStoreDefault("jpeg_quality", gJPEGQuality, (uint32_t) 70);



        gDeltaEnabled = false;


        WUPSConfigAPI_Init(options, ConfigMenuOpenedCallback, ConfigMenuClosedCallback);


        WUPSButtonCombo_ComboStatus decreaseStatus = WUPS_BUTTON_COMBO_COMBO_STATUS_INVALID_STATUS;

        WUPSButtonCombo_Error decreaseError = WUPS_BUTTON_COMBO_ERROR_UNKNOWN_ERROR;

        auto decreaseResult = WUPSButtonComboAPI::CreateComboPressDown("HN GamePad Live: Decrease Resolution", DEFAULT_DECREASE_COMBO, DecreaseResolutionCallback, nullptr, decreaseStatus, decreaseError);

        if (decreaseResult && decreaseError == WUPS_BUTTON_COMBO_ERROR_SUCCESS) {
            gDecreaseResolutionComboHandle = decreaseResult->getHandle();

            DEBUG_FUNCTION_LINE("Decrease combo: error=%d status=%d", decreaseError, decreaseStatus);

            if (decreaseStatus == WUPS_BUTTON_COMBO_COMBO_STATUS_VALID) {
                DEBUG_FUNCTION_LINE("Decrease combo is VALID and ACTIVE");
            } else if (decreaseStatus == WUPS_BUTTON_COMBO_COMBO_STATUS_CONFLICT) {
                DEBUG_FUNCTION_LINE("Decrease combo has a CONFLICT and is INACTIVE");
            }

            // Keep the ButtonCombo object alive.
            sButtonComboInstances.emplace_front(std::move(*decreaseResult));
        } else {
            DEBUG_FUNCTION_LINE("Failed to register decrease combo: error=%d status=%d", decreaseError, decreaseStatus);
        }


        WUPSButtonCombo_ComboStatus increaseStatus = WUPS_BUTTON_COMBO_COMBO_STATUS_INVALID_STATUS;

        WUPSButtonCombo_Error increaseError = WUPS_BUTTON_COMBO_ERROR_UNKNOWN_ERROR;

        auto increaseResult = WUPSButtonComboAPI::CreateComboPressDown("HN GamePad Live: Increase Resolution", DEFAULT_INCREASE_COMBO, IncreaseResolutionCallback, nullptr, increaseStatus, increaseError);

        if (increaseResult && increaseError == WUPS_BUTTON_COMBO_ERROR_SUCCESS) {
            gIncreaseResolutionComboHandle = increaseResult->getHandle();

            DEBUG_FUNCTION_LINE("Increase combo: error=%d status=%d", increaseError, increaseStatus);

            if (increaseStatus == WUPS_BUTTON_COMBO_COMBO_STATUS_VALID) {
                DEBUG_FUNCTION_LINE("Increase combo is VALID and ACTIVE");
            } else if (increaseStatus == WUPS_BUTTON_COMBO_COMBO_STATUS_CONFLICT) {
                DEBUG_FUNCTION_LINE("Increase combo has a CONFLICT and is INACTIVE");
            }

            // Keep the ButtonCombo object alive.
            sButtonComboInstances.emplace_front(std::move(*increaseResult));
        } else {
            DEBUG_FUNCTION_LINE("Failed to register increase combo: error=%d status=%d", increaseError, increaseStatus);
        }

        WUPSButtonCombo_ComboStatus toggleStatus = WUPS_BUTTON_COMBO_COMBO_STATUS_INVALID_STATUS;

        WUPSButtonCombo_Error toggleError = WUPS_BUTTON_COMBO_ERROR_UNKNOWN_ERROR;

        auto toggleResult = WUPSButtonComboAPI::CreateComboPressDown("HN GamePad Live: Toggle Enabled", DEFAULT_TOGGLE_ENABLED_COMBO, ToggleEnabledCallback, nullptr, toggleStatus, toggleError);

        if (toggleResult && toggleError == WUPS_BUTTON_COMBO_ERROR_SUCCESS) {
            gToggleEnabledComboHandle = toggleResult->getHandle();

            DEBUG_FUNCTION_LINE("Toggle combo: error=%d status=%d", toggleError, toggleStatus);

            if (toggleStatus == WUPS_BUTTON_COMBO_COMBO_STATUS_VALID) {
                DEBUG_FUNCTION_LINE("Toggle combo is VALID and ACTIVE");
            } else if (toggleStatus == WUPS_BUTTON_COMBO_COMBO_STATUS_CONFLICT) {
                DEBUG_FUNCTION_LINE("Toggle combo has a CONFLICT and is INACTIVE");
            }

            sButtonComboInstances.emplace_front(std::move(*toggleResult));
        } else {
            DEBUG_FUNCTION_LINE("Failed to register toggle combo: error=%d status=%d", toggleError, toggleStatus);
        }
    }

} // namespace StreamMii
