// SPDX-License-Identifier: GPL-3.0-or-later
// HN GamePad Live: independent implementation of a length-prefixed JSON protocol.
#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>

namespace HNInput {
struct State {
    uint32_t buttons = 0;
    std::array<float,4> axes{};
    bool valid = false;
};
inline float cleanAxis(float v) {
    return std::isfinite(v) ? std::clamp(v,-1.0f,1.0f) : 0.0f;
}
inline std::string encode(const State &state) {
    char axisText[128];
    std::snprintf(axisText,sizeof(axisText),"%.5f,%.5f,%.5f,%.5f",
      cleanAxis(state.axes[0]), cleanAxis(state.axes[1]),cleanAxis(state.axes[2]),cleanAxis(state.axes[3]));
    std::string json = "{\"axes\":[";
    json += axisText; json += "],\"buttons\":[";
    for(unsigned i=0;i<16;++i) {
        if(i) json += ',';
        json += (state.buttons & (1u<<i)) ? "{\"pressed\":true,\"value\":1}" : "{\"pressed\":false,\"value\":0}";
    }
    json += "],\"connected\":";
    json += state.valid ? "true" : "false";
    json += ",\"id\":\"HN GamePad Live\",\"index\":0,\"mapping\":\"standard\",\"timestamp\":0}";
    return std::to_string(json.size()) + "#" + json;
}
// Consume exactly one message; -1 invalid, 0 incomplete, >0 complete length.
inline int requestSize(const std::string &bytes) {
    size_t i=0, size=0;
    while(i<bytes.size() && bytes[i]!='#') {
        if(i>=4 || bytes[i]<'0' || bytes[i]>'9') return -1;
        size=size*10+(bytes[i]-'0');
        ++i;
    }
    if(i==bytes.size()) return 0;
    if(i==0 || size>1024 || size==0) return -1;
    return bytes.size()>=i+1+size ? static_cast<int>(i+1+size) : 0;
}
}
