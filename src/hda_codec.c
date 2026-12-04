/* SPDX-License-Identifier: MPL-2.0 */
#include "hda_codec.h"

enum {
    GET_PARAMETER = 0xf00,
    GET_PIN_SENSE = 0xf09,
    GET_DIP_SIZE = 0xf2e,
    GET_ELD_BYTE = 0xf2f,
    GET_CONNECTION_LIST = 0xf02,
    SET_STREAM_CHANNEL = 0x706,
    SET_PIN_CONTROL = 0x707,
    SET_POWER_STATE = 0x705,
    SET_CONNECTION = 0x701,
    SET_STREAM_FORMAT = 0x200,
    SET_CHANNEL_COUNT = 0x72d,
    SET_DIGITAL_CONTROL = 0x70d,
    SET_CHANNEL_SLOT = 0x734,
    SET_DIP_INDEX = 0x730,
    SET_DIP_DATA = 0x731,
    SET_DIP_TRANSMIT = 0x732
};

static bool query(struct HdaCodec* codec, unsigned node, unsigned verb, unsigned payload, uint32_t* value)
{
    uint32_t command = ((uint32_t)codec->address << 28) | (node << 20) | (verb << 8) | payload;
    return codec->command(codec->context, command, value);
}

static bool set(struct HdaCodec* codec, unsigned node, unsigned verb, unsigned payload)
{
    uint32_t ignored;
    return query(codec, node, verb, payload, &ignored);
}

bool hdaStereoSink(const uint8_t* eld, unsigned length)
{
    if (length < 20 || (eld[0] >> 3) != 2 || (eld[5] & 0x0c) || eld[2] * 4u > length - 4) {
        return false;
    }

    unsigned offset = 20 + (eld[4] & 31);
    unsigned count = eld[5] >> 4;
    unsigned end = 4 + eld[2] * 4u;
    if (offset > end || count * 3 > end - offset) {
        return false;
    }
    for (unsigned i = 0; i < count; ++i, offset += 3) {
        if ((eld[offset] >> 3) == 1 && (eld[offset] & 7) >= 1 && (eld[offset + 1] & 4) && (eld[offset + 2] & 1)) {
            return true;
        }
    }
    return false;
}

static bool supportedPin(struct HdaCodec* codec, unsigned node)
{
    uint32_t caps, sense, size;
    if (!query(codec, node, GET_PARAMETER, 0x0c, &caps) || (caps & 0x90) != 0x90 ||
        !query(codec, node, GET_PIN_SENSE, 0, &sense) || (sense >> 30) != 3 ||
        !query(codec, node, GET_DIP_SIZE, 8, &size) || size < 20 || size > 256) {
        return false;
    }

    uint8_t eld[256];
    for (unsigned i = 0; i < size; ++i) {
        uint32_t value;
        if (!query(codec, node, GET_ELD_BYTE, i, &value) || !(value & 0x80000000u)) {
            return false;
        }
        eld[i] = value;
    }
    return hdaStereoSink(eld, size);
}

static bool findConverter(struct HdaCodec* codec, unsigned node, unsigned index)
{
    uint32_t caps, pcm, formats;
    if (!query(codec, node, GET_PARAMETER, 9, &caps) || ((caps >> 20) & 15) != 0 || !(caps & (1u << 9)) ||
        !(caps & 1)) {
        return false;
    }
    unsigned owner = (caps & (1u << 4)) ? node : codec->group;
    if (!query(codec, owner, GET_PARAMETER, 0x0a, &pcm) || (pcm & 0x20040) != 0x20040 ||
        !query(codec, owner, GET_PARAMETER, 0x0b, &formats) || !(formats & 1)) {
        return false;
    }

    codec->connection = index;
    codec->converter = node;
    return true;
}

static bool findPath(struct HdaCodec* codec, unsigned pin)
{
    uint32_t length;
    if (!query(codec, pin, GET_PARAMETER, 0x0e, &length)) {
        return false;
    }
    unsigned bits = (length & 0x80) ? 16 : 8;
    unsigned range = 1u << (bits - 1);
    unsigned index = 0, previous = 0;
    uint32_t packed = 0;
    for (unsigned i = 0; i < (length & 0x7f); ++i) {
        if (!(i % (32 / bits)) && !query(codec, pin, GET_CONNECTION_LIST, i, &packed)) {
            return false;
        }
        unsigned last = packed & (range - 1);
        unsigned first = (packed & range) ? previous + 1 : last;
        if (!first || last > 127 || last < first || ((packed & range) && !previous)) {
            return false;
        }
        for (unsigned n = first; n <= last && index < 256; ++n, ++index) {
            if (findConverter(codec, n, index)) {
                codec->pin = pin;
                return true;
            }
        }
        previous = last;
        packed >>= bits;
    }
    return false;
}

bool hdaFindHdmi(struct HdaCodec* codec)
{
    uint32_t groups;
    if (!query(codec, 0, GET_PARAMETER, 4, &groups)) {
        return false;
    }
    unsigned first = (groups >> 16) & 255;
    for (unsigned group = first; group < first + (groups & 255) && group <= 127; ++group) {
        uint32_t type, nodes;
        if (!query(codec, group, GET_PARAMETER, 5, &type) || (type & 255) != 1 ||
            !query(codec, group, GET_PARAMETER, 4, &nodes)) {
            continue;
        }
        codec->group = group;
        unsigned start = (nodes >> 16) & 255;
        for (unsigned n = start; n < start + (nodes & 255) && n <= 127; ++n) {
            uint32_t caps;
            if (query(codec, n, GET_PARAMETER, 9, &caps) && ((caps >> 20) & 15) == 4 && supportedPin(codec, n) &&
                findPath(codec, n)) {
                return true;
            }
        }
    }
    return false;
}

void hdaMuteHdmi(struct HdaCodec* codec)
{
    set(codec, codec->converter, SET_STREAM_CHANNEL, 0);
    set(codec, codec->pin, SET_DIP_TRANSMIT, 0);
    set(codec, codec->pin, SET_PIN_CONTROL, 0);
}

bool hdaEnableHdmi(struct HdaCodec* codec, unsigned stream)
{
    unsigned pin = codec->pin, dac = codec->converter;
    if (!stream || stream > 15 || !supportedPin(codec, pin)) {
        return false;
    }

    /* Stereo 16-bit PCM at 48 kHz, channels FL/FR. */
    if (!set(codec, codec->group, SET_POWER_STATE, 0) || !set(codec, dac, SET_POWER_STATE, 0) ||
        !set(codec, pin, SET_POWER_STATE, 0) || !set(codec, pin, SET_CONNECTION, codec->connection) ||
        !set(codec, dac, SET_STREAM_FORMAT, 0x11) || !set(codec, dac, SET_CHANNEL_COUNT, 1) ||
        !set(codec, dac, SET_DIGITAL_CONTROL, 1) || !set(codec, dac, SET_STREAM_CHANNEL, stream << 4) ||
        !set(codec, pin, SET_PIN_CONTROL, 0x40)) {
        return false;
    }
    for (unsigned i = 0; i < 8; ++i) {
        if (!set(codec, pin, SET_CHANNEL_SLOT, ((i < 2 ? i : 15) << 4) | i)) {
            return false;
        }
    }

    /* HDMI Audio InfoFrame: two channels, FL/FR, remaining fields refer to the stream. */
    static const uint8_t infoframe[14] = {0x84, 1, 10, 0x70, 1};
    if (!set(codec, pin, SET_DIP_TRANSMIT, 0) || !set(codec, pin, SET_DIP_INDEX, 0)) {
        return false;
    }
    for (unsigned i = 0; i < sizeof(infoframe); ++i) {
        if (!set(codec, pin, SET_DIP_DATA, infoframe[i])) {
            return false;
        }
    }
    return set(codec, pin, SET_DIP_INDEX, 0) && set(codec, pin, SET_DIP_TRANSMIT, 0xc0);
}
