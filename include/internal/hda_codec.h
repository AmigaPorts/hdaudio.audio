/* SPDX-License-Identifier: MPL-2.0 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

struct HdaCodec {
    void* context;
    bool (*command)(void* context, uint32_t verb, uint32_t* response);
    uint8_t address;
    uint8_t group;
    uint8_t pin;
    uint8_t converter;
    uint8_t connection;
};

bool hdaFindHdmi(struct HdaCodec* codec);
bool hdaEnableHdmi(struct HdaCodec* codec, unsigned stream);
void hdaMuteHdmi(struct HdaCodec* codec);
bool hdaStereoSink(const uint8_t* eld, unsigned length);
