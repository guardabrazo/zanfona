/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Zanfoña contributors */
/* Zanfoña's screen on the host: the firmware's own drawing (firmware/src/zanfona_scene.c on gfx.c) into a
 * 240 x 240 picture, for a look before flashing.
 *   cc -w -Ibuild/gen -Ifirmware/src tools/zf_screen.c -o build/zf_screen
 *   build/zf_screen OUT.ppm [angle=DEG] [key=K] [amp=A] [chien=C] [on=MASK] [tab=T] [oct=O]  (then PNG: tools/zf_screen.py) */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define __attribute__(x)
static uint16_t fb[240 * 240];
static void lcd_sync(void) {}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p)
{
    uint32_t i, j;
    for (j = 0; j < h; j++)
        for (i = 0; i < w; i++)
            if (x + i < 240 && y + j < 240)
                fb[(y + j) * 240 + x + i] = (uint16_t)((p[j * w + i] >> 8) | (p[j * w + i] << 8));
}
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{
    uint32_t i, j;
    for (j = 0; j < h; j++)
        for (i = 0; i < w; i++)
            if (x + i < 240 && y + j < 240)
                fb[(y + j) * 240 + x + i] = c;
}
#include "gfx.c"
#include "zanfona_scene.c"

int main(int argc, char **argv)
{
    zs_t z = {0};
    int i, key = -1;
    FILE *f;
    z.on = 0x3Bu;                      /* G/C in G: chanterelles, trompette, mouche, gros bourdon */
    z.tuning = "G/C in G";
    z.pressure = 700;
    z.chien_t = 500;
    z.key = -1;
    z.right = 0;
    for (i = 2; i < argc; i++) {
        char *eq = strchr(argv[i], '=');
        int v = eq ? atoi(eq + 1) : 0;
        if (!strncmp(argv[i], "angle=", 6)) z.angle = (uint16_t)(v * 65536 / 360);
        else if (!strncmp(argv[i], "key=", 4)) key = v;
        else if (!strncmp(argv[i], "amp=", 4)) memset(z.amp, v, 6);
        else if (!strncmp(argv[i], "chien=", 6)) z.chien = (uint8_t)v;
        else if (!strncmp(argv[i], "on=", 3)) z.on = (uint8_t)strtol(eq + 1, 0, 0);
        else if (!strncmp(argv[i], "tab=", 4)) z.tab = (uint8_t)v;
        else if (!strncmp(argv[i], "oct=", 4)) z.octave = (int8_t)v;
        else if (!strncmp(argv[i], "phase=", 6)) z.phase = (uint8_t)v;
    }
    z.key = (int8_t)key;
    z.tangent = (int8_t)(key >= 3 ? key - 2 : 0);
    zs_full(&z);
    f = fopen(argv[1], "wb");
    if (!f)
        return 1;
    fprintf(f, "P6\n240 240\n255\n");
    for (i = 0; i < 240 * 240; i++) {
        uint16_t c = fb[i];
        unsigned char rgb[3] = {(unsigned char)((c >> 11) * 255 / 31), (unsigned char)(((c >> 5) & 63) * 255 / 63), (unsigned char)((c & 31) * 255 / 31)};
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
    return 0;
}
