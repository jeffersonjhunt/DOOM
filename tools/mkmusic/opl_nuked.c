/* One Off Doom: Chocolate Doom's OPL interface (opl.h) on Nuked-OPL3, run offline.
 *
 * In Chocolate Doom, opl.c drives a chip through a driver, and opl_sdl.c is the emulator driver: register writes go
 * to Nuked-OPL3 (OPL3_WriteRegBuffered, the timer registers kept aside), and callbacks wait in opl_queue.c's queue
 * until the audio mixer's clock reaches them. Here there is no audio device: OPL_RenderToEnd pops the callbacks in
 * time order and, between them, generates the samples up to each callback's time.
 *
 * One difference from opl_sdl.c, on purpose: while a callback runs, the clock reads the callback's own scheduled time,
 * not the sample it landed on. opl_sdl.c's clock is the mixer's, so each event is a fraction of a sample late and the
 * next is scheduled from there, and a song drifts slower by up to a sample per event. DMX on DOS counts 140 Hz timer
 * ticks and does not drift, so neither does this. Each callback still takes effect at the first sample at or after its
 * time, as in opl_sdl.c.
 *
 * OPL_InitRegisters is opl.c's, unchanged in effect (Copyright(C) 2005-2014 Simon Howard, GPL-2.0-or-later).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "opl.h"
#include "opl_queue.h"
#include "opl3.h"
#include "mkmusic.h"

static opl3_chip chip;
static opl_callback_queue_t *queue;
static uint64_t current_time;   /* us since OPL_Init: the time of the callback running now */
static uint64_t samples_done;   /* samples generated since OPL_Init */
int mkmusic_opl3;                       /* --opl3 (mkmusic.h) */
static unsigned int sample_rate = MKMUSIC_RATE;
static int register_num;

opl_init_result_t OPL_Init(unsigned int port_base)
{
    (void) port_base;
    OPL3_Reset(&chip, sample_rate);
    if (queue == NULL)
    {
        queue = OPL_Queue_Create();
    }
    OPL_Queue_Clear(queue);
    current_time = 0;
    samples_done = 0;
    register_num = 0;

    /* The machine being modelled is an AdLib or Sound Blaster: an OPL2. (Nuked-OPL3 is an OPL3, and with OPL3's
     * NEW bit left clear it behaves as the OPL2; i_oplmusic.c sets that bit only for an OPL3 with DMXOPTION=-opl3.)
     * With --opl3, an OPL3 card, as DMX drove one given DMXOPTION=-opl3: 18 voices, and each channel's pan. */
    return mkmusic_opl3 ? OPL_INIT_OPL3 : OPL_INIT_OPL2;
}

void OPL_Shutdown(void)
{
    if (queue != NULL)
    {
        OPL_Queue_Destroy(queue);
        queue = NULL;
    }
}

void OPL_SetSampleRate(unsigned int rate)
{
    /* The renderer's rate is fixed; i_oplmusic.c passes snd_samplerate, which compat sets to the same. */
    if (rate != MKMUSIC_RATE)
    {
        fprintf(stderr, "mkmusic: OPL sample rate %u ignored; rendering at %u Hz\n", rate, MKMUSIC_RATE);
    }
}

/* opl_sdl.c's WriteRegister: the timer registers are not the chip's sound, the rest go to the chip, buffered as the
 * emulator driver does. */
static void WriteChipRegister(unsigned int reg, unsigned int value)
{
    switch (reg)
    {
        case OPL_REG_TIMER1:
        case OPL_REG_TIMER2:
        case OPL_REG_TIMER_CTRL:
            break;

        default:
            OPL3_WriteRegBuffered(&chip, (uint16_t) reg, (uint8_t) value);
            break;
    }
}

void OPL_WritePort(opl_port_t port, unsigned int value)
{
    switch (port)
    {
        case OPL_REGISTER_PORT:
            register_num = (int) value;
            break;

        case OPL_REGISTER_PORT_OPL3:
            register_num = (int) value | 0x100;
            break;

        case OPL_DATA_PORT:
            WriteChipRegister((unsigned int) register_num, value);
            break;
    }
}

unsigned int OPL_ReadPort(opl_port_t port)
{
    (void) port;
    return 0;
}

unsigned int OPL_ReadStatus(void)
{
    return 0;
}

void OPL_WriteRegister(int reg, int value)
{
    OPL_WritePort((reg & 0x100) ? OPL_REGISTER_PORT_OPL3 : OPL_REGISTER_PORT, (unsigned int) reg & 0xff);
    OPL_WritePort(OPL_DATA_PORT, (unsigned int) value);
}

opl_init_result_t OPL_Detect(void)
{
    return mkmusic_opl3 ? OPL_INIT_OPL3 : OPL_INIT_OPL2;
}

/* opl.c's OPL_InitRegisters: the register set-up Doom does at start-up, odd ranges and all. */
void OPL_InitRegisters(int opl3)
{
    int r;

    for (r = OPL_REGS_LEVEL; r <= OPL_REGS_LEVEL + OPL_NUM_OPERATORS; ++r)
    {
        OPL_WriteRegister(r, 0x3f);
    }
    for (r = OPL_REGS_ATTACK; r <= OPL_REGS_WAVEFORM + OPL_NUM_OPERATORS; ++r)
    {
        OPL_WriteRegister(r, 0x00);
    }
    for (r = 1; r < OPL_REGS_LEVEL; ++r)
    {
        OPL_WriteRegister(r, 0x00);
    }

    OPL_WriteRegister(OPL_REG_TIMER_CTRL, 0x60);
    OPL_WriteRegister(OPL_REG_TIMER_CTRL, 0x80);
    OPL_WriteRegister(OPL_REG_WAVEFORM_ENABLE, 0x20);

    if (opl3)
    {
        OPL_WriteRegister(OPL_REG_NEW, 0x01);
        for (r = OPL_REGS_LEVEL; r <= OPL_REGS_LEVEL + OPL_NUM_OPERATORS; ++r)
        {
            OPL_WriteRegister(r | 0x100, 0x3f);
        }
        for (r = OPL_REGS_ATTACK; r <= OPL_REGS_WAVEFORM + OPL_NUM_OPERATORS; ++r)
        {
            OPL_WriteRegister(r | 0x100, 0x00);
        }
        for (r = 1; r < OPL_REGS_LEVEL; ++r)
        {
            OPL_WriteRegister(r | 0x100, 0x00);
        }
    }

    OPL_WriteRegister(OPL_REG_FM_MODE, 0x40);

    if (opl3)
    {
        OPL_WriteRegister(OPL_REG_NEW, 0x01);
    }
}

void OPL_SetCallback(uint64_t us, opl_callback_t callback, void *data)
{
    OPL_Queue_Push(queue, callback, data, current_time + us);
}

void OPL_AdjustCallbacks(float factor)
{
    OPL_Queue_AdjustCallbacks(queue, current_time, factor);
}

void OPL_ClearCallbacks(void)
{
    OPL_Queue_Clear(queue);
}

/* Single-threaded: callbacks run only inside OPL_RenderToEnd, so there is nothing to lock. */
void OPL_Lock(void)
{
}

void OPL_Unlock(void)
{
}

void OPL_Delay(uint64_t us)
{
    (void) us;
}

void OPL_SetPaused(int paused)
{
    /* i_oplmusic.c unpauses on PlaySong and pauses only on PauseSong, which mkmusic never calls. */
    if (paused)
    {
        fprintf(stderr, "mkmusic: OPL_SetPaused(1) ignored\n");
    }
}

int16_t *OPL_RenderToEnd(size_t *count, uint64_t *end_us, uint64_t max_us)
{
    int16_t *out = NULL;
    size_t cap = 0;
    size_t n = 0;

    *end_us = current_time;
    while (!OPL_Queue_IsEmpty(queue))
    {
        uint64_t t = OPL_Queue_Peek(queue);
        /* The first sample at or after t, as opl_sdl.c rounds. */
        uint64_t target = (t * sample_rate + OPL_SECOND - 1) / OPL_SECOND;
        opl_callback_t callback;
        void *data;

        if (t > max_us)
        {
            fprintf(stderr, "mkmusic: song runs past %.0f s; giving up\n", (double) max_us / OPL_SECOND);
            free(out);
            return NULL;
        }

        while (samples_done < target)
        {
            int16_t lr[2];

            if (n + 1 >= cap)
            {
                int16_t *grown;

                cap = cap ? cap * 2 : (size_t) sample_rate * 8;
                grown = realloc(out, cap * sizeof(*out));
                if (grown == NULL)
                {
                    fprintf(stderr, "mkmusic: out of memory\n");
                    free(out);
                    return NULL;
                }
                out = grown;
            }
            OPL3_GenerateResampled(&chip, lr);
            if (mkmusic_opl3)
            {
                out[n++] = lr[0];       /* stereo: left, right */
                out[n++] = lr[1];
            }
            else
            {
                out[n++] = (int16_t) (((int32_t) lr[0] + (int32_t) lr[1]) / 2);
            }
            ++samples_done;
        }

        if (!OPL_Queue_Pop(queue, &callback, &data))
        {
            break;
        }
        current_time = t;
        *end_us = t;
        callback(data);
    }

    *count = n;
    if (out == NULL)
    {
        out = malloc(sizeof(*out));
    }
    return out;
}
