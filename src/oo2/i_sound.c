/* One Off Doom: the card's sound effects (D8, #13) and music (D9, #14).
 *
 * - I_InitSound takes the sound card (unless -nosfx and -nomusic both) and, unless -nosfx, loads DOOM.APP's SFX.BNK
 *   (tools/mksfx.py): each sample with SND_FLOAD, straight from the file, so none passes through program RAM; then
 *   each effect is defined on its sample (EFFECT_DEF), numbered as S_sfx is, so PLAY takes id's sfx number. All of
 *   them, once: OODOS 2.13 holds 256 sound objects (SND_OBJECTS). With no card or a busy one, there is no sound; with
 *   -nosfx, or a load that fails (the card then closed and taken again, so nothing of it stays), no effects. Each is
 *   said once.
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
 * - Music: each song is DOOM.APP's D_NAME.MP3 (tools/mkmusic.py), played by the card's MP3 stream (the owner,
 *   2026-12-23, #14). s_sound.c names the song (I_OORegisterSong); I_PlaySong opens the file and a stream on it, and
 *   each NEED the card sends (with the input events) is answered with one SND_FLOAD of the next 128 KB, straight from
 *   the file by DMA. At the start, eight of them at once, for the level's load; after that, at most one a second
 *   (I_SubmitSound's Pace): a load is a synchronous SND_FLOAD that DOOM waits through (about 130 ms, findings §26),
 *   so a burst would stall play. At the file's end, a looping song has a second stream opened on the same file and
 *   queued behind the first (STREAM_NEXT), then STREAM_END, so the card goes on to it with no gap; at its TRACK,
 *   the first is gone and the same is done again. A queue that fails is tried again each second.
 * - Events lost: each stream is asked its state (STREAM_STATUS), one the card has closed or played out is let go,
 *   and each is taken to want its next chunk, in case a TRACK, a STREAM_ENDED or a NEED was among them.
 * - I_SetMusicVolume: id's 0-15, times 17, as the card's level for its streams (SOP_MIX).
 *
 * The card's own counts, a record: effects played, PLAYs refused, finished and stolen; songs, chunks loaded and
 * their bytes, chunks refused, underruns, tracks and queues that failed (I_SoundCounts, under -oosfxsum, s_sound.c). */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <ctype.h>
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

static boolean		card;		/* the card is ours */
static boolean		on;		/* and the effects loaded */
static boolean		musicon;	/* and music not turned off (-nomusic) */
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
    /* one way out: what's on the card already is freed by I_InitSound's snd_close after a failure */
    fs_close (h);
    if (t)
	free (t);	/* the SDK's free() doesn't promise to take a null */
    if (handle)
	free (handle);
    return bad;
}

/* Music (D9): the song playing, its file, and up to two streams on it: the one playing and the one queued behind */
#define CHUNK	0x20000L	/* 128 KB a NEED */
typedef struct
{
    unsigned		h;	/* the stream's handle, 0 none */
    unsigned long	pos;	/* the file's next byte for it */
    boolean		ended;	/* all of the file sent, and STREAM_END */
    boolean		need;	/* a NEED waiting for Pace */
} stream_t;
typedef struct
{
    stream_t		st[2];
    char		song[16];	/* "D_E1M1" */
    unsigned		songfh;
    boolean		songopen, songloop;
    unsigned long	songlen;
    int32_t		lastload;	/* I_GetTime's, at Pace's last load or queue */
    unsigned long	songs, loads, bytes, mrefused, underruns, tracks, qfail;
} music_t;
#define PACE	35	/* Pace: a load at most every 35 tics, a second */
static music_t*		M;	/* On the heap, from I_InitSound: the data bank is 64 KB */

#define NOPE	"I_InitSound: %s, so no %s\n"	/* one string: the data bank is 64 KB */

void I_InitSound (void)
{
    char	why[340];
    unsigned	e;
    boolean	sfx = !M_CheckParm ("-nosfx");

    musicon = !M_CheckParm ("-nomusic");
    if (!sfx && !musicon)
    {
	printf (NOPE, "-nosfx -nomusic", "sound");
	return;
    }
    if ((e = snd_open ()) != 0)
    {
	printf ("I_InitSound: no sound card (error %u), so no sound\n", e);
	musicon = false;
	return;
    }
    card = true;
    atexit (I_ShutdownSound);	/* every way out gives the card back, I_Error's too */
    if (musicon && (M = calloc (1, sizeof (music_t))) == 0)
	musicon = false;
    if (!sfx)
    {
	printf (NOPE, "-nosfx", "effects");
	return;
    }
    voices = calloc (256, 1);
    if (!voices)
	strcpy (why, "no memory");
    if (!voices || Load (why))
    {
	printf (NOPE, why, "effects");
	snd_close ();		/* what was loaded freed: the card is taken again for the music alone */
	if (snd_open () != 0)
	    card = musicon = false;
	return;
    }
    on = true;
}

void I_ShutdownSound (void)
{
    if (card)
    {
	card = on = musicon = false;
	snd_close ();
    }
}


static void Stream1 (unsigned op, unsigned h)
{
    unsigned char	a[2];

    a[0] = (unsigned char)h;
    a[1] = (unsigned char)(h >> 8);
    Cmd (op, a, 2, 0, 0);
}

/* A stream on the song, in slot i: 0, or why not */
static unsigned OpenStream (int i)
{
    unsigned char		a[15];	/* on the stack: the card's arguments mustn't cross a bank */
    struct snd_cmd		b;
    struct os_regs		r;
    unsigned			e;
    unsigned long		p;

    memset (a, 0, sizeof a);
    a[2] = 1;			/* MP3: the rate and the channels are the frames' */
    a[5] = 1;			/* stereo */
    a[8] = 0x20;		/* the ring: 2 MB (+6-9), sixteen chunks */
    a[12] = (unsigned char)(CHUNK >> 16);	/* the chunk: 128 KB (+10-12) */
    b.len = sizeof b;
    b.op = SOP_STREAM_OPEN;
    b.arglen = sizeof a;
    b.args = a;
    b.res = 0;
    b.reslen = 0;
    /* OO-2: the SDK's snd_cmd (0.6.0 too) doesn't give back STREAM_OPEN's handle (A), so the call is made raw */
    p = (unsigned long)&b;
    if ((e = os_call (SND_CMD, (unsigned)p, (unsigned)(p >> 16), &r)) != 0)
	return e;
    M->st[i].h = r.a;
    M->st[i].pos = 0;
    M->st[i].ended = false;
    return 0;
}

/* A looping song's next pass: a stream on the same file, queued behind slot i's (STREAM_NEXT) */
static void Queue (int i)
{
    unsigned char	q[4];

    if (!M->songloop || M->st[i ^ 1].h)
	return;
    if (OpenStream (i ^ 1) != 0)
    {
	M->qfail++;		/* Pace tries again in a second */
	return;
    }
    q[0] = (unsigned char)M->st[i].h;
    q[1] = (unsigned char)(M->st[i].h >> 8);
    q[2] = (unsigned char)M->st[i ^ 1].h;
    q[3] = (unsigned char)(M->st[i ^ 1].h >> 8);
    if (Cmd (SOP_STREAM_NEXT, q, 4, 0, 0) != 0)
    {
	M->qfail++;		/* not queued, it would play at once over the first: let go, and tried again */
	snd_free (M->st[i ^ 1].h);
	M->st[i ^ 1].h = 0;
    }
}

/* The next chunk of the song into slot i's stream, as a NEED asks */
static void Feed (int i)
{
    unsigned char	a[6];
    unsigned long	n, loaded = 0, pos;
    unsigned		obj, e;
    stream_t*		s;

    if (!M || !M->songopen || !M->st[i].h || M->st[i].ended)
	return;
    s = &M->st[i];
    n = M->songlen - s->pos;
    if (n > CHUNK)
	n = CHUNK;
    memset (a, 0, sizeof a);
    a[0] = (unsigned char)s->h;
    a[1] = (unsigned char)(s->h >> 8);
    if (fs_seek (M->songfh, (long)s->pos, FSS_SET, &pos) != 0
	|| (e = snd_fload (SOP_STREAM_DATA, a, sizeof a, M->songfh, n, &obj, 0, &loaded)) != 0 || loaded != n)
    {
	M->mrefused++;		/* the ring full (a NEED already answered), or the file: the next NEED tries again */
	return;
    }
    M->loads++;
    M->bytes += loaded;
    s->pos += loaded;
    if (s->pos < M->songlen)
	return;
    s->ended = true;
    Queue (i);			/* queued before the end: so the first can't have ended with nothing behind it */
    Stream1 (SOP_STREAM_END, s->h);
}

static int Slot (unsigned h)
{
    return !M || !h ? -1 : M->st[0].h == h ? 0 : M->st[1].h == h ? 1 : -1;
}

/* A stream the card has finished with: freed in OODOS's table too */
static void Gone (int i)
{
    if (i < 0)
	return;
    snd_free (M->st[i].h);		/* 0, even if the card has closed it itself (TRACK): OODOS's slot is freed */
    M->st[i].h = 0;
}

/* Sound card events were lost (i_input.c's IEF_LOST, or the card's SEV_LOST): which voices are done is no longer
   known, so DOOM takes them all for done */
/* A looping song whose last stream has all its data and nothing queued behind it: queued (after a failed queue or
   lost events). 1 if one was tried. */
static int Requeue (void)
{
    int	i;

    for (i = 0; i < 2; i++)
	if (M->songloop && M->st[i].h && M->st[i].ended && !M->st[i ^ 1].h)
	{
	    Queue (i);
	    return 1;
	}
    return 0;
}

/* A waiting NEED answered, or a failed queue tried again: at most one a second (I_SubmitSound, every frame) */
static void Pace (void)
{
    int32_t	now = I_GetTime ();
    int		i;

    if (!M || now - M->lastload < PACE)
	return;
    for (i = 0; i < 2; i++)
	if (M->st[i].h && M->st[i].need)
	{
	    M->st[i].need = false;
	    M->lastload = now;
	    Feed (i);
	    return;
	}
    if (Requeue ())
	M->lastload = now;
}

void I_SoundLost (void)
{
    int			v, i;
    unsigned char	a[2], r[21];

    if (on)
	for (v = 0; v < 256; v++)
	    voices[v] &= ~BUSY;
    if (!M)
	return;
    for (i = 0; i < 2; i++)
	if (M->st[i].h)
	{
	    a[0] = (unsigned char)M->st[i].h;
	    a[1] = (unsigned char)(M->st[i].h >> 8);
	    if (Cmd (SOP_STREAM_STATUS, a, 2, r, sizeof r) != 0 || r[0] == 5)
		Gone (i);	/* closed by the card (a TRACK lost) or played out (a STREAM_ENDED lost) */
	    else
		M->st[i].need = true;	/* a NEED may have been lost: a ring with no room refuses it, and no harm */
	}
    Requeue ();
}

/* A sound card event from the input queue (i_input.c) */
void I_SoundEvent (struct in_sound* e)
{
    unsigned	h = e->data[0] | e->data[1] << 8;

    if (!card)
	return;
    /* A stream's events go by its handle. OODOS gives the lowest free handle, so a new song's stream may have the
       old one's: an event of the old song's still queued at the change (a STREAM_ENDED in that very tic) would be
       taken for the new one's. Accepted (D9-4): it needs a song to end in the tic another starts. */
    if (e->event == SEV_LOST)
	I_SoundLost ();
    else if (e->event == SEV_NEED)
    {
	if (Slot (h) >= 0)
	    M->st[Slot (h)].need = true;	/* answered by Pace */
	PROF_PUSH(PR_MUSIC); Pace (); PROF_POP();	/* the music's feeding, a part of its own (P3b) */
    }
    else if (M && e->event == SEV_TRACK)
    {
	M->tracks++;		/* the queued stream plays: the first is gone, and the next loop is queued at its end */
	Gone (Slot (e->data[2] | e->data[3] << 8));
	if (Slot (h) >= 0 && M->st[Slot (h)].ended)
	    Queue (Slot (h));
    }
    else if (M && e->event == SEV_UNDERRUN)
	M->underruns++;
    else if (e->event == SEV_STREAM_ENDED)
	Gone (Slot (h));
    else if (on && (e->event == SEV_VOICE_DONE || e->event == SEV_VOICE_STOLEN))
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
    if (M)
	printf ("oomusiccard %s songs %lu loads %lu bytes %lu refused %lu underruns %lu tracks %lu queuefail %lu\n",
		musicon ? "on" : "off", M->songs, M->loads, M->bytes, M->mrefused, M->underruns, M->tracks, M->qfail);
    else
	printf ("oomusiccard off\n");
}

void I_UpdateSound (void) {}
void I_SubmitSound (void)
{
    PROF_PUSH(PR_MUSIC); Pace (); PROF_POP();	/* every frame (D_DoomLoop): the music's paced loads; the profile's music part (P3b) */
}
void I_SetChannels (void) {}

int I_GetSfxLumpNum (sfxinfo_t* sfx)
{
    char	name[16];

    sprintf (name, "ds%s", sfx->name);
    return W_GetNumForName (name);
}

/* Music (D9, #14) */
void I_InitMusic (void) {}
void I_ShutdownMusic (void) {}

void I_SetMusicVolume (int volume)
{
    unsigned char	a[2];

    if (!musicon)
	return;
    if (volume < 0) volume = 0;
    if (volume > 15) volume = 15;	/* id's first call is 127 (S_SetMusicVolume) */
    a[0] = 3;				/* the streams' level */
    a[1] = (unsigned char)(volume * 17);
    Cmd (SOP_MIX, a, 2, 0, 0);
}

int I_RegisterSong (void* data) { (void)data; return 1; }

int I_OORegisterSong (char* name)
{
    int	i;

    if (!M)
	return 1;
    strcpy (M->song, "D_");
    for (i = 0; name[i] && i < 8; i++)
	M->song[2 + i] = (char)toupper (name[i]);
    M->song[2 + i] = 0;
    return 1;
}

void I_StopSong (int handle)
{
    int	i;

    (void)handle;
    if (!M)
	return;
    for (i = 0; i < 2; i++)
	if (M->st[i].h)
	{
	    snd_free (M->st[i].h);	/* closes it, and frees OODOS's slot even if the card closed it itself */
	    M->st[i].h = 0;
	}
    if (M->songopen)
	fs_close (M->songfh);
    M->songopen = false;
}

void I_PlaySong (int handle, int looping)
{
    char		path[300];
    unsigned		e;
    int			i;

    if (!M)
	return;
    I_StopSong (handle);
    if (!musicon || !M->song[0])
	return;
    sprintf (path, "%s/%s.MP3", I_BundleDir (), M->song);
    if ((e = fs_open (path, FSO_READ, &M->songfh)) == 0)
    {
	M->songopen = true;
	if ((e = fs_seek (M->songfh, 0, FSS_END, &M->songlen)) == 0 && M->songlen == 0)
	    e = E_BADARG;
	if (e == 0)
	    e = OpenStream (0);
    }
    if (e != 0)
    {
	printf ("I_PlaySong: %s: error %u\n", path, e);
	I_StopSong (handle);
	return;
    }
    M->songloop = looping != 0;
    M->songs++;
    /* Eight chunks at once, 64 s: id starts the music at the level's start (P_SetupLevel's S_Start), before the level
       loads, and the card's NEEDs aren't answered until it has */
    for (i = 0; i < 8 && !M->st[0].ended; i++)
	Feed (0);
    M->lastload = I_GetTime ();
}

void I_PauseSong (int handle)
{
    (void)handle;
    if (!M)
	return;
    if (M->st[0].h) Stream1 (SOP_STREAM_PAUSE, M->st[0].h);
    if (M->st[1].h) Stream1 (SOP_STREAM_PAUSE, M->st[1].h);
}

void I_ResumeSong (int handle)
{
    (void)handle;
    if (!M)
	return;
    if (M->st[0].h) Stream1 (SOP_STREAM_RESUME, M->st[0].h);
    if (M->st[1].h) Stream1 (SOP_STREAM_RESUME, M->st[1].h);
}

void I_UnRegisterSong (int handle) { (void)handle; }
