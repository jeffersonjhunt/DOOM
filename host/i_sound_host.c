/* One Off Doom: the host build's sound, silent. */
#include <stdio.h>
#include "doomdef.h"
#include "i_sound.h"
#include "w_wad.h"

/* id's i_sound.c defines this, and m_misc.c's defaults name it (SNDSERV is on in doomdef.h). */
char *sndserver_filename = "sndserver";

void I_InitSound(void) {}
void I_UpdateSound(void) {}
void I_SubmitSound(void) {}
void I_ShutdownSound(void) {}
void I_SetChannels(void) {}
void I_SoundCounts(void) {}

int I_GetSfxLumpNum(sfxinfo_t *sfx)
{
    char name[16];
    sprintf(name, "ds%s", sfx->name);
    return W_GetNumForName(name);
}

int I_StartSound(int id, int vol, int sep, int pitch, int priority)
{
    (void)vol; (void)sep; (void)pitch; (void)priority;
    return id;
}

void I_StopSound(int handle) { (void)handle; }
int I_SoundIsPlaying(int handle) { (void)handle; return 0; }
void I_UpdateSoundParams(int handle, int vol, int sep, int pitch) { (void)handle; (void)vol; (void)sep; (void)pitch; }

void I_InitMusic(void) {}
void I_ShutdownMusic(void) {}
void I_SetMusicVolume(int volume) { (void)volume; }
void I_PauseSong(int handle) { (void)handle; }
void I_ResumeSong(int handle) { (void)handle; }
int I_RegisterSong(void *data) { (void)data; return 1; }
void I_PlaySong(int handle, int looping) { (void)handle; (void)looping; }
void I_StopSong(int handle) { (void)handle; }
void I_UnRegisterSong(int handle) { (void)handle; }
