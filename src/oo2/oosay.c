/* One Off Doom: printf for DOOM and DOOMTEST on the OO-2, so a test on COM1 sees what they print (#41).
 *
 * From OODOS 2.13 COM1 is a terminal of its own, and doesn't show what a program on the screen prints. An ESC _
 * string, which the screen never shows, is sent to COM1 as well (OODOS's Programmer's Guide, chapter 3, CON_WRITE's
 * escape codes; the SDK's starter, say()). So each printf here prints its text, then the same text again as an
 * ESC _ string, its line ends as CR LF: COM1 gets what the screen shows.
 *
 * The card build sends every printf and vprintf here by its command line (-Dprintf=OO_printf -Dvprintf=OO_vprintf,
 * the Makefile's OO2FLAGS), so id's files are unchanged. This is the one place to change when SDK 0.4.0's debugging
 * channel comes (the owner, 2026-12-19: "for now ESC codes work").
 *
 * The text is formatted into a buffer from the heap, not the data bank, which is nearly full; a longer text is cut
 * at SAYMAX - 1 bytes. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#define SAYMAX 512

static char *text;

int OO_vprintf(const char *format, va_list arg)
{
    const char *p;
    int n;

    if (!text) {
        text = malloc(SAYMAX);
        if (!text)
            return -1;
    }
    n = vsnprintf(text, SAYMAX, format, arg);
    fputs(text, stdout);
    fputs("\033_", stdout);
    for (p = text; *p; p++) {
        if (*p == '\n')
            putc('\r', stdout);
        putc(*p, stdout);
    }
    fputs("\033\\", stdout);
    fflush(stdout);
    return n;
}

int OO_printf(const char *format, ...)
{
    va_list arg;
    int n;

    va_start(arg, format);
    n = OO_vprintf(format, arg);
    va_end(arg);
    return n;
}
