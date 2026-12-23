/* One Off Doom: renders one of DOOM's MUS songs to PCM, as DOS DOOM 1.9 played it on an AdLib, a Sound Blaster or an
 * OPL3 card (D9, #14).
 *
 *   mkmusic WAD LUMPNAME OUT.raw [--wav OUT.wav] [--opl3] [--gain N]
 *
 * OUT.raw is signed 16-bit little-endian PCM at 44,100 Hz: one pass of the song, from its start to the end of its
 * score, without looping. Mono from an OPL2 (an AdLib or Sound Blaster: DMX's 9 voices); with --opl3, stereo (left,
 * right) from an OPL3 as DMX drove one given DMXOPTION=-opl3: 18 voices, each channel hard left, right or centre by
 * its pan. The build uses --opl3 (the owner, 2026-12-23, #14). --gain multiplies every sample by N, and fails if one
 * would clip. OUT.raw "-" is the standard output (the summary then goes to the standard error). --wav also writes the same samples as a WAV file, for listening.
 *
 * The playback is Chocolate Doom's: i_oplmusic.c, its emulation of the DMX music driver, plays the song (converted
 * from MUS to MIDI by mus2mid.c, as Chocolate Doom does) on the GENMIDI instruments, set up as DOOM 1.9's DMX:
 * DMX's Doom 1.9 voice allocation, music volume at the top (127). The chip is Nuked-OPL3 (opl_nuked.c). Built and run
 * on the build machine; the output is made from the WAD and is never committed. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdint.h>

#include "doomtype.h"
#include "i_sound.h"
#include "w_wad.h"
#include "opl.h"
#include "mkmusic.h"

#define MAX_SONG_US (30 * 60 * OPL_SECOND)  /* no DOOM song is near half an hour */
#define MUSIC_VOLUME 127                    /* i_oplmusic.c's top volume */

int snd_samplerate = MKMUSIC_RATE;

static unsigned char *wad;
static long wad_len;
static const char *wad_name;

static void die(const char *what)
{
    fprintf(stderr, "mkmusic: %s\n", what);
    exit(1);
}

static uint32_t le32(const unsigned char *p)
{
    return (uint32_t) p[0] | ((uint32_t) p[1] << 8) | ((uint32_t) p[2] << 16) | ((uint32_t) p[3] << 24);
}

static void load_wad(const char *path)
{
    FILE *f = fopen(path, "rb");

    if (f == NULL || fseek(f, 0, SEEK_END) != 0 || (wad_len = ftell(f)) < 12 || fseek(f, 0, SEEK_SET) != 0)
    {
        fprintf(stderr, "mkmusic: can't read %s\n", path);
        exit(1);
    }
    wad = malloc((size_t) wad_len);
    if (wad == NULL || fread(wad, 1, (size_t) wad_len, f) != (size_t) wad_len)
    {
        fprintf(stderr, "mkmusic: can't read %s\n", path);
        exit(1);
    }
    fclose(f);
    if (memcmp(wad, "IWAD", 4) != 0 && memcmp(wad, "PWAD", 4) != 0)
    {
        fprintf(stderr, "mkmusic: %s is not a WAD\n", path);
        exit(1);
    }
    wad_name = path;
}

/* The last lump of that name in the directory, as W_CheckNumForName finds it; NULL if there is none. */
static unsigned char *find_lump(const char *name, int *len)
{
    uint32_t numlumps = le32(wad + 4);
    uint32_t dir = le32(wad + 8);
    char want[8];
    uint32_t i;
    size_t k;

    if (dir > (uint32_t) wad_len || numlumps > ((uint32_t) wad_len - dir) / 16)
    {
        fprintf(stderr, "mkmusic: %s has a bad directory\n", wad_name);
        exit(1);
    }
    memset(want, 0, sizeof(want));
    for (k = 0; k < 8 && name[k] != '\0'; ++k)
    {
        want[k] = (char) toupper((unsigned char) name[k]);
    }
    for (i = numlumps; i-- > 0;)
    {
        const unsigned char *e = wad + dir + 16 * i;
        char have[8];
        uint32_t pos = le32(e), size = le32(e + 4);

        for (k = 0; k < 8; ++k)
        {
            have[k] = (char) toupper(e[8 + k]);
            if (have[k] == '\0')
            {
                memset(have + k, 0, 8 - k);
                break;
            }
        }
        if (memcmp(have, want, 8) == 0)
        {
            if (pos > (uint32_t) wad_len || size > (uint32_t) wad_len - pos)
            {
                fprintf(stderr, "mkmusic: lump %s runs past the end of %s\n", name, wad_name);
                exit(1);
            }
            *len = (int) size;
            return wad + pos;
        }
    }
    return NULL;
}

/* w_wad.h, for i_oplmusic.c's GENMIDI */
void *W_CacheLumpName(const char *name, int tag)
{
    int len;
    unsigned char *p;

    (void) tag;
    p = find_lump(name, &len);
    if (p == NULL)
    {
        fprintf(stderr, "mkmusic: no %s lump in %s\n", name, wad_name);
        exit(1);
    }
    return p;
}

void W_ReleaseLumpName(const char *name)
{
    (void) name;
}

static void put16(FILE *f, unsigned v)
{
    fputc((int) (v & 0xff), f);
    fputc((int) ((v >> 8) & 0xff), f);
}

static void put32(FILE *f, uint32_t v)
{
    put16(f, v & 0xffff);
    put16(f, v >> 16);
}

static void write_samples(FILE *f, const int16_t *s, size_t n)
{
    size_t i;

    for (i = 0; i < n; ++i)
    {
        put16(f, (uint16_t) s[i]);
    }
}

static void write_file(const char *path, const int16_t *s, size_t n, int wav)
{
    FILE *f = strcmp(path, "-") == 0 ? stdout : fopen(path, "wb");

    if (f == NULL)
    {
        fprintf(stderr, "mkmusic: can't write %s\n", path);
        exit(1);
    }
    if (wav)
    {
        uint32_t bytes = (uint32_t) (n * 2);

        fwrite("RIFF", 1, 4, f);
        put32(f, 36 + bytes);
        fwrite("WAVEfmt ", 1, 8, f);
        put32(f, 16);
        put16(f, 1);                    /* PCM */
        put16(f, mkmusic_opl3 ? 2 : 1); /* channels: stereo for --opl3, else mono */
        put32(f, MKMUSIC_RATE);
        put32(f, MKMUSIC_RATE * 2 * (mkmusic_opl3 ? 2 : 1));     /* bytes a second */
        put16(f, mkmusic_opl3 ? 4 : 2); /* bytes a frame */
        put16(f, 16);                   /* bits a sample */
        fwrite("data", 1, 4, f);
        put32(f, bytes);
    }
    write_samples(f, s, n);
    if (fclose(f) != 0)
    {
        fprintf(stderr, "mkmusic: can't write %s\n", path);
        exit(1);
    }
}

int main(int argc, char **argv)
{
    const char *raw_path, *wav_path = NULL;
    unsigned char *genmidi, *song;
    int genmidi_len, song_len;
    void *handle;
    int16_t *pcm;
    size_t n;
    uint64_t end_us;

    int gain = 1, i;
    size_t k;

    for (i = 4; i < argc; i++)
    {
        if (strcmp(argv[i], "--opl3") == 0)
            mkmusic_opl3 = 1;
        else if (strcmp(argv[i], "--wav") == 0 && i + 1 < argc)
            wav_path = argv[++i];
        else if (strcmp(argv[i], "--gain") == 0 && i + 1 < argc && atoi(argv[i + 1]) >= 1)
            gain = atoi(argv[++i]);
        else
            argc = 0;
    }
    if (argc < 4)
    {
        fprintf(stderr, "usage: mkmusic WAD LUMPNAME OUT.raw [--wav OUT.wav] [--opl3] [--gain N]\n");
        return 2;
    }
    raw_path = argv[3];
    if (strlen(argv[2]) > 8)
    {
        die("a lump name is at most 8 characters");
    }

    load_wad(argv[1]);
    genmidi = find_lump("GENMIDI", &genmidi_len);
    if (genmidi == NULL || genmidi_len < 8 + (128 + 47) * 36 || memcmp(genmidi, "#OPL_II#", 8) != 0)
    {
        die("the WAD has no usable GENMIDI lump");
    }
    song = find_lump(argv[2], &song_len);
    if (song == NULL)
    {
        fprintf(stderr, "mkmusic: no %s lump in %s\n", argv[2], argv[1]);
        return 1;
    }
    if (song_len < 4 || memcmp(song, "MUS\x1a", 4) != 0)
    {
        fprintf(stderr, "mkmusic: %s is not a MUS lump\n", argv[2]);
        return 1;
    }

    /* As Chocolate Doom's S_Init does for Doom 1.9, then I_InitMusic, then the volume, then the song. */
    I_SetOPLDriverVer(opl_doom_1_9);
    snd_dmxoption = mkmusic_opl3 ? "-opl3" : "";
    if (!music_opl_module.Init())
    {
        die("the OPL music driver didn't start");
    }
    music_opl_module.SetMusicVolume(MUSIC_VOLUME);
    handle = music_opl_module.RegisterSong(song, song_len);
    if (handle == NULL)
    {
        fprintf(stderr, "mkmusic: %s didn't convert to MIDI\n", argv[2]);
        return 1;
    }
    /* Not looping: when the song's track ends, i_oplmusic.c schedules nothing more, so the render stops there. */
    music_opl_module.PlaySong(handle, false);
    pcm = OPL_RenderToEnd(&n, &end_us, MAX_SONG_US);
    if (pcm == NULL)
    {
        return 1;
    }
    music_opl_module.StopSong();
    music_opl_module.UnRegisterSong(handle);
    music_opl_module.Shutdown();

    /* --gain: every sample times N, the songs' levels relative to each other kept; a sample it would clip fails */
    for (k = 0; k < n; k++)
    {
        int32_t v = (int32_t) pcm[k] * gain;

        if (v > 32767 || v < -32768)
        {
            fprintf(stderr, "mkmusic: %s clips at a gain of %d\n", argv[2], gain);
            return 1;
        }
        pcm[k] = (int16_t) v;
    }
    write_file(raw_path, pcm, n, 0);
    if (wav_path != NULL)
    {
        write_file(wav_path, pcm, n, 1);
    }
    if (mkmusic_opl3)
    {
        n /= 2;                         /* frames */
    }
    fprintf(strcmp(raw_path, "-") == 0 ? stderr : stdout, "%s: %lu samples, %.3f s (end of song at %.6f s)\n", argv[2], (unsigned long) n,
           (double) n / MKMUSIC_RATE, (double) end_us / OPL_SECOND);
    free(pcm);
    free(wad);
    return 0;
}
