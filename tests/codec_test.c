/* SPDX-License-Identifier: MPL-2.0 */
#include "hda_codec.h"
#include <assert.h>
#include <string.h>

struct Fixture {
    uint8_t eld[28];
    unsigned writes;
    uint8_t info[14];
    unsigned info_size;
    bool connected;
    bool active;
    unsigned stream;
    unsigned slots;
    unsigned connection;
};

static bool verb(void* user, uint32_t word, uint32_t* result)
{
    struct Fixture* f = user;
    unsigned n = (word >> 20) & 255;
    unsigned v = (word >> 8) & 4095;
    unsigned p = word & 255;
    *result = 0;
    assert(word >> 28 == 2);
    if (v == 0xf00 && p == 4) {
        *result = n == 0 ? 0x10001 : 0x20005;
    } else if (v == 0xf00 && p == 5 && n == 1) {
        *result = 1;
    } else if (v == 0xf00 && p == 9) {
        *result = n == 6 ? 4u << 20 : n == 4 ? 0x201 : 0x100000;
    } else if (v == 0xf00 && p == 12 && n == 6) {
        *result = 0x90;
    } else if (v == 0xf09 && n == 6) {
        *result = f->connected ? 0xc0000000 : 0;
    } else if (v == 0xf2e && n == 6 && p == 8) {
        *result = sizeof(f->eld);
    } else if (v == 0xf2f && n == 6 && p < sizeof(f->eld)) {
        *result = 0x80000000u | f->eld[p];
    } else if (v == 0xf00 && n == 6 && p == 14) {
        *result = 2;
    } else if (v == 0xf02 && p == 0 && n == 6) {
        *result = 0x8402; /* entries 2 and a range ending at 4 */
    } else if (v == 0xf00 && n == 1 && p == 10) {
        *result = 0x20040;
    } else if (v == 0xf00 && n == 1 && p == 11) {
        *result = 1;
    } else if (v == 0x706 && n == 4) {
        f->stream = p;
    } else if (v == 0x701 && n == 6) {
        f->connection = p;
    } else if (v == 0x732 && n == 6) {
        f->active = p == 0xc0;
    } else if (v == 0x731 && n == 6) {
        assert(f->info_size < sizeof(f->info));
        f->info[f->info_size++] = p;
    } else if (v == 0x734 && n == 6) {
        unsigned i = f->slots++;
        assert(i < 8 && p == ((i < 2 ? i : 15) * 16 + i));
    } else if (v >> 8 == 0xf) {
        return false;
    }
    if (v >> 8 != 0xf) {
        ++f->writes;
    }
    return true;
}

int main(void)
{
    struct Fixture f = {.eld = {16, 0, 6, 0, 2, 0x10, [22] = 9, 4, 1}};
    assert(hdaStereoSink(f.eld, sizeof(f.eld)));
    assert(!hdaStereoSink(f.eld, 22));
    f.eld[4] = 31;
    assert(!hdaStereoSink(f.eld, sizeof(f.eld)));
    f.eld[4] = 2;
    f.eld[5] |= 4; /* DisplayPort uses a different InfoFrame layout. */
    assert(!hdaStereoSink(f.eld, sizeof(f.eld)));
    f.eld[5] &= ~4;
    struct HdaCodec codec = {.context = &f, .command = verb, .address = 2};
    assert(!hdaFindHdmi(&codec));
    f.connected = true;
    assert(hdaFindHdmi(&codec));
    assert(codec.pin == 6 && codec.converter == 4 && codec.connection == 2);
    assert(!f.writes);
    assert(hdaEnableHdmi(&codec, 1));
    assert(f.connection == 2 && f.stream == 16 && f.slots == 8 && f.active);
    const uint8_t frame[14] = {0x84, 1, 10, 0x70, 1};
    assert(f.info_size == sizeof(frame) && !memcmp(frame, f.info, sizeof(frame)));
    hdaMuteHdmi(&codec);
    assert(!f.active && f.stream == 0);
    f.eld[23] = 3;
    assert(!hdaEnableHdmi(&codec, 1));
    return 0;
}
