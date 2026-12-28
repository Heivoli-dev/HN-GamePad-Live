// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
namespace HNInput {
void Start();
void Stop();
void SetEnabled(bool enabled);
bool IsEnabled();
// IPv4 address in network byte order; zero means no active PC client.
uint32_t ClientIPv4();
}
