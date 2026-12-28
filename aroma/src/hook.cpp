// SPDX-License-Identifier: GPL-3.0-or-later
#include "capture.hpp"
#include "config.hpp"
#include <gx2/display.h>
#include <gx2/swap.h>
#include <wups.h>
DECL_FUNCTION(void, GX2CopyColorBufferToScanBuffer_hook, const GX2ColorBuffer *colorBuffer, GX2ScanTarget scanTarget) {
    real_GX2CopyColorBufferToScanBuffer_hook(colorBuffer, scanTarget);
    if (StreamMii::gEnabled.load() && scanTarget == GX2_SCAN_TARGET_DRC && colorBuffer)
        StreamMii::CaptureFrame(colorBuffer);
}
WUPS_MUST_REPLACE(GX2CopyColorBufferToScanBuffer_hook, WUPS_LOADER_LIBRARY_GX2, GX2CopyColorBufferToScanBuffer);
