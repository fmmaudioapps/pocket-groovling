// Copyright (c) 2026 FMM. MIT, see LICENSE. The little mathematics the band and the beat share.
#pragma once
#include <stdint.h>
extern float waves[513];                            // one round of a sine, filled by band_start
static inline float mix(float a, float b, float t) { return a + (b - a) * t; }
static inline float clamp(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static inline float larger(float a, float b) { return a > b ? a : b; }
static inline float size_of(float x) { return x < 0 ? -x : x; }
static inline float soft(float x) { x = clamp(x, -3, 3); const float q = x * x; return x * (27 + q) / (27 + 9 * q); }
static inline float power2(float x)
{
    if (x < -120) return 0;                             // smaller than any sound; below this the trick with the bits breaks
    int whole = (int) x; if ((float) whole > x) --whole;
    const float f = x - (float) whole;
    union { int32_t i; float f; } u = { (whole + 127) << 23 };
    return u.f * (1 + f * (0.693147f + f * (0.240227f + f * (0.0555041f + f * (0.0096181f + f * (0.0013334f + f * 0.000154f))))));
}
static inline float tangent(float x) { const float q = x * x; return x * (1 + q * (0.333333f + q * (0.133333f + q * (0.053968f + q * 0.021869f)))) ; }
static inline float round_of(float phase)                  // the same for a phase that is between 0 and 1 already
{
    const float at = phase * 512; const int i = (int) at;
    return waves[i] + (waves[i + 1] - waves[i]) * (at - (float) i);
}
static inline float sine(float phase)                      // one round is 1
{
    phase -= (float) (int) phase; if (phase < 0) phase += 1;
    const float at = phase * 512; const int i = (int) at;
    return waves[i] + (waves[i + 1] - waves[i]) * (at - (float) i);
}
