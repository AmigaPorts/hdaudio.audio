/* SPDX-License-Identifier: MPL-2.0 */
#include <libraries/ahi_sub.h>
#include <stddef.h>

#define MODE_NAME "HDAudio:HDMI 16 bit stereo"

struct Mode {
    struct TagItem attributes[6];
    ULONG end;
    char name[sizeof(MODE_NAME)];
} __attribute__((packed));

struct ModeFile {
    ULONG form, form_size, type;
    ULONG audn, driver_size;
    char driver[sizeof("hdaudio")];
    ULONG audm, mode_size;
    struct Mode mode;
    char padding[sizeof(struct Mode) & 1];
} __attribute__((packed));

/* Driver ID 0x001f is reserved by AHI for experimental drivers. */
const struct ModeFile mode_file __attribute__((used, section(".data"))) = {ID_FORM, sizeof(struct ModeFile) - 8,
    ID_AHIM, ID_AUDN, sizeof("hdaudio"), "hdaudio", ID_AUDM, sizeof(struct Mode),
    {{{AHIDB_AudioID, 0x001f0002}, {AHIDB_Volume, TRUE}, {AHIDB_Panning, TRUE}, {AHIDB_Stereo, TRUE},
         {AHIDB_HiFi, FALSE}, {AHIDB_Name, offsetof(struct Mode, name)}},
        TAG_DONE, MODE_NAME},
    {}};
