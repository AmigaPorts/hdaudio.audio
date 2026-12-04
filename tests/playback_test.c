/* SPDX-License-Identifier: MPL-2.0 */
#include "audio.h"
#include "hda_controller.h"

#include <stdio.h>
#include <utility/hooks.h>
#include <proto/exec.h>

struct HdaController {
    struct Task* consumer;
    struct Task* worker;
    ULONG notify, period;
    ULONG sent, mixed, ticks, periods, mismatches, stops;
    BOOL mono, fail_start;
};

static ULONG player(struct Hook* hook asm("a0"), struct AHIAudioCtrlDrv* control asm("a2"))
{
    struct HdaController* c = hook->h_Data;
    /* Include passes both longer and shorter than a DMA period. */
    control->ahiac_BuffSamples = (c->ticks++ & 1) ? 96 : 500;
    return 0;
}

static ULONG mixer(struct Hook* hook asm("a0"), struct AHIAudioCtrlDrv* control asm("a2"), WORD* data asm("a1"))
{
    struct HdaController* c = hook->h_Data;
    for (ULONG i = 0; i < control->ahiac_BuffSamples; ++i) {
        WORD sample = (WORD)++c->mixed;
        *data++ = sample;
        if (!c->mono) {
            *data++ = -sample;
        }
    }
    return 0;
}

BOOL hdaStart(struct HdaController* c, ULONG frames, struct Task* worker, ULONG signal_mask)
{
    c->worker = worker;
    c->period = signal_mask;
    return frames == HDA_FRAMES && !c->fail_start;
}

BOOL hdaSubmit(struct HdaController* c, const WORD* data, ULONG frames)
{
    for (ULONG i = 0; i < frames; ++i) {
        WORD expected = (WORD)++c->sent;
        if (*data++ != expected || *data++ != (c->mono ? expected : -expected)) {
            ++c->mismatches;
        }
    }
    ++c->periods;
    Signal(c->consumer, c->notify);
    return TRUE;
}

void hdaStop(struct HdaController* c)
{
    ++c->stops;
    c->worker = NULL;
}

static BOOL run(struct AudioBase* base, ULONG notify, BOOL mono)
{
    struct HdaController backend = {.consumer = FindTask(NULL), .notify = notify, .mono = mono, .fail_start = TRUE};
    struct Hook tick = {.h_Entry = (APTR)player, .h_Data = &backend};
    struct Hook mix = {.h_Entry = (APTR)mixer, .h_Data = &backend};
    struct AHIAudioCtrlDrv control = {.ahiac_BuffType = mono ? AHIST_M16S : AHIST_S16S,
        .ahiac_BuffSize = 2000,
        .ahiac_PlayerFunc = &tick,
        .ahiac_MixerFunc = &mix};
    struct AudioStream stream = {.base = base, .control = &control, .controller = &backend};
    InitSemaphore(&stream.stopped);

    if (startPlayback(&stream) == AHIE_OK || stream.worker || stream.mix || backend.worker) {
        return FALSE;
    }
    stopPlayback(&stream);
    backend.fail_start = FALSE;
    if (startPlayback(&stream) != AHIE_OK) {
        return FALSE;
    }
    if (startPlayback(&stream) != AHIE_OK) {
        stopPlayback(&stream);
        return FALSE;
    }
    for (unsigned i = 0; i < 10; ++i) {
        SetSignal(0, notify);
        Signal(backend.worker, backend.period);
        Wait(notify);
    }
    stopPlayback(&stream);
    stopPlayback(&stream);
    printf("%s: %lu fixed periods, %lu variable AHI passes, %lu frames, %lu mismatches, %lu stops\n",
        mono ? "mono" : "stereo", backend.periods, backend.ticks, backend.sent, backend.mismatches, backend.stops);
    return backend.periods == 10 && backend.ticks == 9 && backend.sent == 2560 && !backend.mismatches &&
        backend.stops == 3 && !backend.worker && !stream.worker && !stream.mix;
}

int main(void)
{
    struct AudioBase base = {.exec = SysBase, .utility = OpenLibrary("utility.library", 36)};
    BYTE bit = AllocSignal(-1);
    BOOL passed = base.utility && bit >= 0 && run(&base, 1UL << bit, FALSE) && run(&base, 1UL << bit, TRUE);
    if (bit >= 0) {
        FreeSignal(bit);
    }
    if (base.utility) {
        CloseLibrary(base.utility);
    }
    return passed ? 0 : 20;
}
