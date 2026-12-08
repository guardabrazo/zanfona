/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Zanfoña contributors */
/* Render the Zanfoña engine to a WAV file, driven by a crank take or a constant speed.
 *
 *   cc -O2 -std=c99 -Idsp tools/zf_render.c dsp/zanfona.c dsp/crank.c -o build/zf_render
 *   build/zf_render OUT.wav [--take takes/X.csv | --speed RPS --secs S] [--notes "t:key,t:key,..."]
 *                   [--set name=value ...] [--solo STRING] [--stats]
 *
 * --notes  times (s) and melody semitones above the open string (0 = open): "0:0,2:5,2.5:7,3:0"
 * --solo   0..5: only that string engaged (chant1 chant2 tromp mouche bourdon gros-bourdon)
 * --stats  per second: crank speed, output peak and RMS, chien impacts, melody pitch estimate */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "zanfona.h"
#include "crank.h"

#define FS 44117.647f

static zf_t zf;

static void wav_header(FILE *f, unsigned frames)
{
    unsigned data = frames * 4, sr = 44118;
    unsigned char h[44] = "RIFF____WAVEfmt \x10\0\0\0\x01\0\x02\0________\x04\0\x10\0data____";
#define PUT32(o, v) do { h[o] = (v) & 255; h[o+1] = ((v) >> 8) & 255; h[o+2] = ((v) >> 16) & 255; h[o+3] = ((v) >> 24) & 255; } while (0)
    PUT32(4, 36 + data);
    PUT32(24, sr);
    PUT32(28, sr * 4);
    PUT32(40, data);
    fwrite(h, 1, 44, f);
}

static int set_param(zf_params_t *p, const char *kv)
{
    char key[64];
    const char *eq = strchr(kv, '=');
    size_t n;
    float v;
    if (!eq || (n = (size_t)(eq - kv)) >= sizeof key)
        return -1;
    memcpy(key, kv, n);
    key[n] = 0;
    v = (float)atof(eq + 1);
#define F(name) if (!strcmp(key, #name)) { p->name = v; return 0; }
#define I(name) if (!strcmp(key, #name)) { p->name = (int)v; return 0; }
    F(pressure) F(chien) F(wheel_gain) F(stroke_gain) I(tuning) F(transpose) F(melody_transpose) I(strings_on) F(detune_cents) F(attack)
    F(bridge_pos) F(bridge_track) F(brightness) F(cotton) F(soft) F(rosin) F(rough) F(couple) F(rattle) F(melody_level) F(drone_level) F(tromp_level) F(buzz_level) F(body) F(mouche_level) F(bourdon_level) F(symp_level) F(body_size) F(body_wood)
    F(delay_mix) F(delay_time_s) F(delay_fb) F(reverb_mix) F(reverb_size) F(volume)
#undef F
#undef I
    return -1;
}

typedef struct { long long t; int s; } ev_t;

int main(int argc, char **argv)
{
    const char *out = NULL, *take = NULL, *notes = NULL;
    float speed = 0.0f, secs = 5.0f;
    int i, solo = -1, stats = 0, nev = 0, cap = 0, ei = 0, strings_set = 0;
    ev_t *ev = NULL;
    double tick_hz = 24e6;
    long long t0 = 0;
    crank_cfg_t cc;
    crank_t cr;
    FILE *f;
    unsigned frames, fr;
    float bl[ZF_BLOCK], br[ZF_BLOCK];
    /* stats */
    double sec_sq = 0, sec_peak = 0, sec_spd = 0;
    unsigned sec_n = 0, sec_blocks = 0, impacts = 0, zc = 0;
    float prev_out = 0;

    zf_init(&zf, FS);
    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--take") && i + 1 < argc)
            take = argv[++i];
        else if (!strcmp(argv[i], "--speed") && i + 1 < argc)
            speed = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "--secs") && i + 1 < argc)
            secs = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "--notes") && i + 1 < argc)
            notes = argv[++i];
        else if (!strcmp(argv[i], "--solo") && i + 1 < argc)
            solo = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--stats"))
            stats = 1;
        else if (!strcmp(argv[i], "--set") && i + 1 < argc) {
            if (!strncmp(argv[i + 1], "strings_on=", 11))
                strings_set = 1;
            if (set_param(&zf.p, argv[++i])) {
                fprintf(stderr, "unknown parameter: %s\n", argv[i]);
                return 2;
            }
        } else
            out = argv[i];
    }
    if (!out) {
        fprintf(stderr, "usage: zf_render OUT.wav [--take X.csv | --speed RPS --secs S] [--notes ...] [--set k=v] [--solo N] [--stats]\n");
        return 2;
    }
    if (solo >= 0)
        zf.p.strings_on = (uint8_t)(1u << solo);
    else if (!strings_set && zf.p.tuning >= 0 && zf.p.tuning < zf_ntunings)
        zf.p.strings_on = zf_tunings[zf.p.tuning].on;      /* the tuning's strings unless given */

    if (take) {
        char line[256];
        FILE *tf = fopen(take, "r");
        if (!tf) {
            perror(take);
            return 1;
        }
        while (fgets(line, sizeof line, tf)) {
            long long tk;
            int st;
            if (line[0] == '#') {
                const char *h = strstr(line, "tick_hz=");
                if (h)
                    tick_hz = atof(h + 8);
                continue;
            }
            if (sscanf(line, "%lld,%d", &tk, &st) != 2)
                continue;
            if (nev == cap) {
                cap = cap ? cap * 2 : 4096;
                ev = realloc(ev, (size_t)cap * sizeof *ev);
            }
            ev[nev].t = tk;
            ev[nev].s = st;
            nev++;
        }
        fclose(tf);
        if (!nev) {
            fprintf(stderr, "no events in %s\n", take);
            return 1;
        }
        t0 = ev[0].t;
        secs = (float)((ev[nev - 1].t - t0) / tick_hz) + 1.0f;
    }
    crank_cfg_default(&cc);
    crank_init(&cr, &cc, (float)tick_hz);

    frames = (unsigned)(secs * FS) / ZF_BLOCK * ZF_BLOCK;
    f = fopen(out, "wb");
    if (!f) {
        perror(out);
        return 1;
    }
    wav_header(f, frames);

    for (fr = 0; fr < frames; fr += ZF_BLOCK) {
        double t = fr / (double)FS;
        float spd, acc;
        /* notes due by now */
        if (notes) {
            static const char *np = NULL;
            static double nt = -1;
            static int nk = 0;
            if (!np)
                np = notes;
            for (;;) {
                if (nt < 0) {
                    if (!*np)
                        break;
                    if (sscanf(np, "%lf:%d", &nt, &nk) != 2) {
                        np = "";
                        break;
                    }
                    np = strchr(np, ',');
                    np = np ? np + 1 : "";
                }
                if (nt > t)
                    break;
                zf_melody(&zf, nk);
                nt = -1;
            }
        }
        /* the crank */
        if (take) {
            long long now = t0 + (long long)(t * tick_hz);
            while (ei < nev && ev[ei].t <= now) {
                if (ev[ei].s >= 0)
                    crank_edge(&cr, (uint32_t)ev[ei].t, ev[ei].s);
                ei++;
            }
            crank_update(&cr, (uint32_t)now);
            spd = cr.speed;
            acc = cr.accel;
        } else {
            float ramp = (float)(t < 0.3 ? t / 0.3 : (t > secs - 0.5 ? 0.0 : 1.0));
            spd = speed * ramp;
            acc = 0.0f;
        }
        zf_control(&zf, spd, acc);
        zf_render(&zf, bl, br, ZF_BLOCK);
        for (i = 0; i < ZF_BLOCK; i++) {
            int l = (int)lrintf(bl[i] * 32767.0f), r = (int)lrintf(br[i] * 32767.0f);
            unsigned char b[4] = {l & 255, (l >> 8) & 255, r & 255, (r >> 8) & 255};
            fwrite(b, 1, 4, f);
            sec_sq += bl[i] * bl[i];
            if (fabsf(bl[i]) > sec_peak)
                sec_peak = fabsf(bl[i]);
            /* zero crossings of the chanterelle's bridge wave: a pitch estimate */
            {
                float o = zf.s[ZF_CHANT1].out;
                if (prev_out <= 0 && o > 0)
                    zc++;
                prev_out = o;
            }
            if (zf.chien.x == 0.0f && zf.chien.u == 0.0f && i == 0) { /* counted below */ }
        }
        sec_spd += spd;
        sec_blocks++;
        sec_n += ZF_BLOCK;
        if (stats && sec_n >= (unsigned)FS) {
            printf("t %5.1f s  speed %5.2f rps  peak %5.3f  rms %6.4f  chant1 %6.1f Hz (zc)  melody +%d\n",
                   t, sec_spd / sec_blocks, sec_peak, sqrt(sec_sq / sec_n), zc * FS / (double)sec_n,
                   zf.melody_semi);
            sec_sq = sec_peak = sec_spd = 0;
            sec_n = sec_blocks = zc = 0;
        }
    }
    (void)impacts;
    fclose(f);
    free(ev);
    fprintf(stderr, "%s: %.1f s\n", out, frames / FS);
    return 0;
}
