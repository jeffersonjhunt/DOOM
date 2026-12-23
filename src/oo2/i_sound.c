/* One Off Doom: the card's sound effects (D8, #13). Music is D9's, and silent here until then.
 *
 * - I_InitSound takes the sound card and loads DOOM.APP's SFX.BNK (tools/mksfx.py): each sample with SND_FLOAD,
 *   straight from the file, so none passes through program RAM; then each effect is defined on its sample
 *   (EFFECT_DEF), numbered as S_sfx is, so PLAY takes id's sfx number. All of them, once: OODOS 2.13 holds 256 sound
 *   objects (SND_OBJECTS). With no card, a busy one, -nosfx, or a load that fails, DOOM runs silent and says why
 *   once.
 * - I_StartSound is the card's PLAY (the owner, 2026-12-22, #13):
 *   - id's volume, 0 to snd_SfxVolume's 15, times 17: 255 at the loudest;
 *   - id's separation as the pan, 128 the centre for both;
 *   - id's pitch as cents, (pitch - 128) * 75 / 4: linuxdoom's steptable, 2^((pitch - 128) / 64);
 *   - id's priority: below 60 is 3, below 100 2, below 120 1, else 0 (3 the card's highest).
 * - A handle is the voice PLAY gave (1-255) with a serial of that voice's (bits 8-14), so a voice the card has given
 *   to another sound isn't taken for the old one. I_SoundIsPlaying is true until the card's VOICE_DONE or
 *   VOICE_STOLEN for it, which come with the input events (i_input.c's INK_SOUND) to I_SoundEvent. Events lost, to
 *   OODOS's full input queue (IEF_LOST, on whatever event comes next: i_input.c tells I_SoundLost) or to the card's
 *   own full ring (SEV_LOST), free every voice in DOOM's eyes: its channels free up, and the card plays on.
 * - I_UpdateSoundParams does nothing: the card can't change a playing voice (docs/requirements.md, A2).
 *
 * The card's own counts, a record: effects played, PLAYs refused, finished and stolen (I_SoundCounts, under
 * -oosfxsum, s_sound.c). */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <os.h>

#include "doomdef.h"
#include "i_system.h"
#include "i_sound.h"
#include "m_argv.h"
#include "sounds.h"
#include "w_wad.h"

/* id's i_sound.c defines this, and m_misc.c's defaults name it (SNDSERV is on in doomdef.h). */
char*	sndserver_filename = "sndserver";

extern char*	I_BundleDir (void);	/* i_system.c */

static boolean		on;		/* the card is ours, and the effects loaded */
/* Each voice's: bits 0-6 how many sounds PLAY has started on it, bit 7 playing as far as the card has told. On the
   heap: the data bank is 64 KB. */
static unsigned char*	voices;
#define BUSY	0x80
static unsigned long	played, refused, finished, stolen;

static unsigned Cmd (unsigned op, const void* args, unsigned n, void* res, unsigned room)
{
    unsigned	got = room;

    return snd_cmd (op, args, n, res, &got);
}

/* SFX.BNK onto the card: 0, or why not into why */
static int Load (char* why)
{
    char		path[300];
    unsigned		h, e, i, nsam, nfx, obj;
    unsigned char	head[12];
    unsigned char*	t = 0;
    unsigned char	args[18];
    unsigned		*handle = 0;
    unsigned long	pos, len, loaded;
    unsigned		got;
    int			bad = 1;

    sprintf (path, "%s/SFX.BNK", I_BundleDir ());
    if ((e = fs_open (path, FSO_READ, &h)) != 0)
    {
	sprintf (why, "%s: error %u", path, e);
	return 1;
    }
    if (fs_read (h, head, sizeof head, &got) || got != sizeof head || memcmp (head, "OOSFX1\0\0", 8))
    {
	sprintf (why, "%s isn't a sound bank", path);
	goto out;
    }
    nsam = head[8] | head[9] << 8;
    nfx = head[10] | head[11] << 8;
    if (nsam == 0 || nfx == 0)
    {
	sprintf (why, "%s is empty: %u samples, %u effects", path, nsam, nfx);
	goto out;
    }
    t = malloc (12u * nsam + 4u * nfx);
    handle = malloc (sizeof (unsigned) * nsam);
    if (!t || !handle)
    {
	sprintf (why, "%s: no memory for its %u samples and %u effects", path, nsam, nfx);
	goto out;
    }
    if (fs_read (h, t, 12u * nsam + 4u * nfx, &got) || got != 12u * nsam + 4u * nfx)
    {
	sprintf (why, "%s is short", path);
	goto out;
    }
    for (i = 0; i < nsam; i++)
    {
	unsigned char*	s = t + 12u * i;

	pos = s[4] | (unsigned long)s[5] << 8 | (unsigned long)s[6] << 16 | (unsigned long)s[7] << 24;
	len = s[8] | (unsigned long)s[9] << 8 | (unsigned long)s[10] << 16 | (unsigned long)s[11] << 24;
	if ((e = fs_seek (h, (long)pos, FSS_SET, &loaded)) != 0)
	{
	    sprintf (why, "sample %u of %u: error %u seeking to %lu", i + 1, nsam, e, pos);
	    goto out;
	}
	memset (args, 0, sizeof args);
	args[8] = s[0];		/* the rate it was recorded at */
	args[9] = s[1];
	loaded = 0;
	if ((e = snd_fload (SOP_SAMPLE_LOAD, args, sizeof args, h, len, &obj, 0, &loaded)) != 0 || loaded != len)
	{
	    sprintf (why, "sample %u of %u: error %u, %lu of %lu bytes", i + 1, nsam, e, loaded, len);
	    goto out;
	}
	handle[i] = obj;
    }
    for (i = 0; i < nfx; i++)
    {
	unsigned char*	f = t + 12u * nsam + 4u * i;
	unsigned	fx = f[0] | f[1] << 8, sam = f[2] | f[3] << 8;

	if (fx >= NUMSFX || sam >= nsam)
	{
	    sprintf (why, "effect %u on sample %u: out of range", fx, sam);
	    goto out;
	}
	memset (args, 0, sizeof args);
	args[0] = (unsigned char)fx;
	args[1] = 1;					/* a sample effect */
	args[2] = (unsigned char)handle[sam];		/* +0-1 the sample; the rate, the envelope 0: one-shot, */
	args[3] = (unsigned char)(handle[sam] >> 8);	/* at the rate it was recorded at, to its end */
	if ((e = Cmd (SOP_EFFECT_DEF, args, 13, 0, 0)) != 0)
	{
	    sprintf (why, "effect %u: error %u", fx, e);
	    goto out;
	}
    }
    bad = 0;
out:
    /* one way out: what's on the card already is freed by the snd_close that follows a failure */
    fs_close (h);
    if (t)
	free (t);	/* the SDK's free() doesn't promise to take a null */
    if (handle)
	free (handle);
    return bad;
}

void I_InitSound (void)
{
    char	why[340];
    unsigned	e;

    if (M_CheckParm ("-nosfx"))
    {
	printf ("I_InitSound: -nosfx, so no sound\n");
	return;
    }
    if ((e = snd_open ()) != 0)
    {
	printf ("I_InitSound: no sound card (error %u), so no sound\n", e);
	return;
    }
    atexit (I_ShutdownSound);	/* every way out gives the card back, I_Error's too */
    voices = calloc (256, 1);
    if (!voices)
	strcpy (why, "no memory");
    if (!voices || Load (why))
    {
	printf ("I_InitSound: %s, so no sound\n", why);
	snd_close ();
	return;
    }
    on = true;
}

void I_ShutdownSound (void)
{
    if (on)
    {
	on = false;
	snd_close ();
    }
}

/* Sound card events were lost (i_input.c's IEF_LOST, or the card's SEV_LOST): which voices are done is no longer
   known, so DOOM takes them all for done */
void I_SoundLost (void)
{
    int	v;

    if (on)
	for (v = 0; v < 256; v++)
	    voices[v] &= ~BUSY;
}

/* A sound card event from the input queue (i_input.c) */
void I_SoundEvent (struct in_sound* e)
{
    if (!on)
	return;
    if (e->event == SEV_LOST)
	I_SoundLost ();
    else if (e->event == SEV_VOICE_DONE || e->event == SEV_VOICE_STOLEN)
    {
	voices[e->data[0]] &= ~BUSY;
	if (e->event == SEV_VOICE_DONE)
	    finished++;
	else
	    stolen++;
    }
}

int I_StartSound (int id, int vol, int sep, int pitch, int priority)
{
    unsigned char	a[7];
    unsigned char	voice = 0;
    int			cents = (pitch - 128) * 75 / 4;

    if (!on)
	return 0;
    if (vol < 0) vol = 0;
    if (vol > 15) vol = 15;
    if (sep < 0) sep = 0;
    if (sep > 255) sep = 255;
    a[0] = (unsigned char)id;
    a[1] = (unsigned char)(vol * 17);
    a[2] = (unsigned char)sep;
    a[3] = priority < 60 ? 3 : priority < 100 ? 2 : priority < 120 ? 1 : 0;
    a[4] = (unsigned char)cents;
    a[5] = (unsigned char)(cents >> 8);
    a[6] = 2;			/* the ES5503 */
    if (Cmd (SOP_PLAY, a, sizeof a, &voice, 1) != 0 || voice == 0)
    {
	refused++;
	return 0;
    }
    played++;
    voices[voice] = (unsigned char)(((voices[voice] + 1) & 0x7F) | BUSY);
    return (voices[voice] & 0x7F) << 8 | voice;
}

int I_SoundIsPlaying (int handle)
{
    int	v = handle & 0xFF;

    return on && v != 0 && voices[v] == ((handle >> 8 & 0x7F) | BUSY);
}

void I_StopSound (int handle)
{
    unsigned char	v = (unsigned char)(handle & 0xFF);

    if (on && I_SoundIsPlaying (handle))
    {
	Cmd (SOP_VOICE_STOP, &v, 1, 0, 0);
	voices[v] &= ~BUSY;
    }
}

void I_UpdateSoundParams (int handle, int vol, int sep, int pitch)
{
    (void)handle; (void)vol; (void)sep; (void)pitch;	/* the card can't, yet (requirements.md, A2) */
}

/* The card's counts, for s_sound.c's -oosfxsum: a record, not a check */
void I_SoundCounts (void)
{
    printf ("oosfxcard %s played %lu refused %lu finished %lu stolen %lu\n", on ? "on" : "off", played, refused,
	    finished, stolen);
}

void I_UpdateSound (void) {}
void I_SubmitSound (void) {}
void I_SetChannels (void) {}

int I_GetSfxLumpNum (sfxinfo_t* sfx)
{
    char	name[16];

    sprintf (name, "ds%s", sfx->name);
    return W_GetNumForName (name);
}

/* Music: D9's (#14). Silent until then. */
void I_InitMusic (void) {}
void I_ShutdownMusic (void) {}
void I_SetMusicVolume (int volume) { (void)volume; }
void I_PauseSong (int handle) { (void)handle; }
void I_ResumeSong (int handle) { (void)handle; }
int I_RegisterSong (void* data) { (void)data; return 1; }
void I_PlaySong (int handle, int looping) { (void)handle; (void)looping; }
void I_StopSong (int handle) { (void)handle; }
void I_UnRegisterSong (int handle) { (void)handle; }
