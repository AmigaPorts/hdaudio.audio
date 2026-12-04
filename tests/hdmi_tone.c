/* SPDX-License-Identifier: MPL-2.0 */
#include <devices/ahi.h>
#include <proto/ahi.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <utility/hooks.h>
#include <stdio.h>
#include <string.h>

struct Library* AHIBase;

enum { MODE_ID = 0x001f0002, FREQUENCY = 48000, FRAMES = 4800 };
static volatile ULONG callbacks;
static WORD samples[2 * FRAMES];

static ULONG tick(void)
{
    ++callbacks;
    return 0;
}

static int playTone(void)
{
    char name[96] = "";
    ULONG bits = 0, frequency = 0;

    if (!AHI_GetAudioAttrs(MODE_ID, NULL, AHIDB_BufferLen, sizeof(name), AHIDB_Name, (ULONG)name, AHIDB_Bits,
            (ULONG)&bits, AHIDB_FrequencyArg, 0, AHIDB_Frequency, (ULONG)&frequency, TAG_DONE) ||
        strcmp(name, "HDAudio:HDMI 16 bit stereo")) {
        puts("The HDAudio HDMI mode is unavailable.");
        return RETURN_FAIL;
    }

    printf("%s (%lu bits, %lu Hz)\n", name, bits, frequency);
    struct Hook player = {.h_Entry = (HOOKFUNC)tick};
    struct AHIAudioCtrl* control = AHI_AllocAudio(AHIA_AudioID, MODE_ID, AHIA_MixFreq, FREQUENCY, AHIA_Channels, 1,
        AHIA_Sounds, 1, AHIA_PlayerFreq, 50UL << 16, AHIA_PlayerFunc, (ULONG)&player, TAG_DONE);
    if (!control) {
        puts("Could not allocate HDMI playback.");
        return RETURN_FAIL;
    }

    /* Whole cycles at 500 Hz on the left and 750 Hz on the right. */
    for (unsigned i = 0; i < FRAMES; ++i) {
        samples[2 * i] = i % 96 < 48 ? 1600 : -1600;
        samples[2 * i + 1] = i % 64 < 32 ? 1600 : -1600;
    }

    struct AHISampleInfo sample = {AHIST_S16S, samples, FRAMES};
    ULONG error = AHI_LoadSound(0, AHIST_SAMPLE, &sample, control);
    if (!error) {
        error = AHI_ControlAudio(control, AHIC_Play, TRUE, TAG_DONE);
        if (!error) {
            AHI_Play(control, AHIP_BeginChannel, 0, AHIP_Sound, 0, AHIP_Freq, FREQUENCY, AHIP_Vol, 0x10000, AHIP_Pan,
                0x8000, AHIP_LoopSound, 0, AHIP_EndChannel, 0, TAG_DONE);
            Delay(100);
            error = AHI_ControlAudio(control, AHIC_Play, FALSE, TAG_DONE);
        }
        AHI_UnloadSound(0, control);
    }

    AHI_FreeAudio(control);
    printf("AHI result %lu, player callbacks %lu\n", error, callbacks);
    return error || !callbacks ? RETURN_FAIL : RETURN_OK;
}

int main(void)
{
    int result = RETURN_FAIL;
    struct MsgPort* port = CreateMsgPort();
    if (!port) {
        return result;
    }

    struct AHIRequest* request = (struct AHIRequest*)CreateIORequest(port, sizeof(*request));
    if (request) {
        request->ahir_Version = 4;
        if (!OpenDevice(AHINAME, AHI_NO_UNIT, (struct IORequest*)request, 0)) {
            AHIBase = (struct Library*)request->ahir_Std.io_Device;
            result = playTone();
            CloseDevice((struct IORequest*)request);
        }
        DeleteIORequest((struct IORequest*)request);
    }

    DeleteMsgPort(port);
    return result;
}
