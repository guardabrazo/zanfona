/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Zanfoña contributors */
/* Small float math without libm: the FM-1 firmware links no C library. Accurate enough for
 * coefficients and control signals (relative error ~1e-4 or better), not for audio-rate
 * synthesis of sines. Single precision only: double is software on the device. */
#ifndef ZMATH_H
#define ZMATH_H

#include <stdint.h>

#define ZM_PI 3.14159265358979f

static inline float zm_floorf(float x)
{
    int32_t i = (int32_t)x;               /* truncates toward zero */
    return (float)(i - (x < (float)i));
}

static inline float zm_fabsf(float x) { return x < 0.0f ? -x : x; }
static inline float zm_minf(float a, float b) { return a < b ? a : b; }
static inline float zm_maxf(float a, float b) { return a > b ? a : b; }
static inline float zm_clampf(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }

/* 2^x: split into integer and fraction, the fraction by a degree-5 polynomial (|rel err| < 2e-7
 * on [0,1)), the integer straight into the exponent bits. */
static inline float zm_exp2f(float x)
{
    union { float f; int32_t i; } u;
    float fl, f, p;
    if (x < -126.0f)
        return 0.0f;
    if (x > 127.0f)
        x = 127.0f;
    fl = zm_floorf(x);
    f = x - fl;
    p = 1.0f + f * (0.693147180f + f * (0.240226507f + f * (0.0555041087f + f * (0.00961812911f +
        f * 0.00133335581f))));
    u.f = p;
    u.i += (int32_t)fl << 23;
    return u.f;
}

static inline float zm_expf(float x) { return zm_exp2f(x * 1.44269504f); }

/* log2 for x > 0: the exponent bits, then the mantissa m in [1,2) by the atanh series:
 * log2(m) = (2 / ln 2) (t + t^3/3 + t^5/5 + t^7/7 + t^9/9), t = (m - 1) / (m + 1) < 1/3 (|err| < 2e-6) */
static inline float zm_log2f(float x)
{
    union { float f; int32_t i; } u;
    float e, m, t, t2;
    u.f = x;
    e = (float)(((u.i >> 23) & 0xFF) - 127);
    u.i = (u.i & 0x007FFFFF) | 0x3F800000;
    m = u.f;
    t = (m - 1.0f) / (m + 1.0f);
    t2 = t * t;
    return e + 2.88539008f * t * (1.0f + t2 * (0.333333333f + t2 * (0.2f + t2 * (0.142857143f + t2 * 0.111111111f))));
}

static inline float zm_powf(float a, float b) { return zm_exp2f(b * zm_log2f(a)); }

/* sin and cos of x radians, any x: reduced to [-pi, pi], then a degree-11 odd polynomial
 * (|err| < 1e-6). For coefficients, not for oscillators. */
static inline float zm_sinf(float x)
{
    float k = zm_floorf(x * (0.5f / ZM_PI) + 0.5f), x2;
    x -= k * (2.0f * ZM_PI);
    if (x > 0.5f * ZM_PI)
        x = ZM_PI - x;
    else if (x < -0.5f * ZM_PI)
        x = -ZM_PI - x;
    x2 = x * x;
    return x * (1.0f + x2 * (-0.166666667f + x2 * (0.00833333333f + x2 * (-1.98412698e-4f +
           x2 * (2.75573192e-6f + x2 * -2.50521084e-8f)))));
}

static inline float zm_cosf(float x) { return zm_sinf(x + 0.5f * ZM_PI); }

/* tan for 0 <= x < pi/2 (filter prewarping) */
static inline float zm_tanf(float x) { return zm_sinf(x) / zm_cosf(x); }

/* atan, any x (|err| < 2e-5 rad) */
static inline float zm_atanf(float x)
{
    float a = zm_fabsf(x), r, z, inv = a > 1.0f;
    if (inv)
        a = 1.0f / a;
    z = a * a;
    r = a * (0.9998660f + z * (-0.3302995f + z * (0.1801410f + z * (-0.0851330f + z * 0.0208351f))));
    if (inv)
        r = 0.5f * ZM_PI - r;
    return x < 0.0f ? -r : r;
}

/* a smooth limiter: x for small x, approaching +-1 (a rational tanh-like curve) */
static inline float zm_softclip(float x)
{
    if (x > 3.0f)
        return 1.0f;
    if (x < -3.0f)
        return -1.0f;
    return x * (27.0f + x * x) / (27.0f + 9.0f * x * x);
}

/* semitones to a frequency ratio */
static inline float zm_semis(float s) { return zm_exp2f(s * (1.0f / 12.0f)); }

#endif
