/* mkmusic: stand-in for Chocolate Doom's i_sound.h (which pulls in the game's headers): the music-module interface,
 * the sound devices and the DMX version enum, as i_oplmusic.c uses them. The struct and enums match the original. */
#ifndef MKMUSIC_I_SOUND_H
#define MKMUSIC_I_SOUND_H
#include <stddef.h>
#include "doomtype.h"

typedef enum
{
    SNDDEVICE_NONE = 0,
    SNDDEVICE_PCSPEAKER = 1,
    SNDDEVICE_ADLIB = 2,
    SNDDEVICE_SB = 3,
    SNDDEVICE_PAS = 4,
    SNDDEVICE_GUS = 5,
    SNDDEVICE_WAVEBLASTER = 6,
    SNDDEVICE_SOUNDCANVAS = 7,
    SNDDEVICE_GENMIDI = 8,
    SNDDEVICE_AWE32 = 9,
    SNDDEVICE_CD = 10,
    SNDDEVICE_FSYNTH = 11,
} snddevice_t;

typedef struct
{
    const snddevice_t *sound_devices;
    int num_sound_devices;
    boolean (*Init)(void);
    void (*Shutdown)(void);
    void (*SetMusicVolume)(int volume);
    void (*PauseMusic)(void);
    void (*ResumeMusic)(void);
    void *(*RegisterSong)(void *data, int len);
    void (*UnRegisterSong)(void *handle);
    void (*PlaySong)(void *handle, boolean looping);
    void (*StopSong)(void);
    boolean (*MusicIsPlaying)(void);
    void (*Poll)(void);
} music_module_t;

extern int snd_samplerate;
extern char *snd_dmxoption;
extern int opl_io_port;

typedef enum {
    opl_doom1_1_666,    /* Doom 1 v1.666 */
    opl_doom2_1_666,    /* Doom 2 v1.666, Hexen, Heretic */
    opl_doom_1_9        /* Doom v1.9, Strife */
} opl_driver_ver_t;

void I_SetOPLDriverVer(opl_driver_ver_t ver);
void I_OPL_DevMessages(char *, size_t);

extern const music_module_t music_opl_module;

#endif
