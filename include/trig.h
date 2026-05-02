#ifndef GUARD_TRIG_H
#define GUARD_TRIG_H

#include "global.h"

extern const s16 gSineTable[1280];

#define SIN_PERIOD 1024

#define CLAMP_SIN_PERIOD(val)                                                                                                              \
    ({                                                                                                                                     \
        s16 clamped = (val) & (SIN_PERIOD - 1);                                                                                            \
        clamped;                                                                                                                           \
    })

#define ONE_CYCLE (SIN_PERIOD - 1)

#define SIN(radAngle) (gSineTable[(radAngle)])
#define COS(radAngle) (gSineTable[(radAngle) + 256])

#define SIN_24_8(radAngle) Q_2_14_TO_Q_24_8(SIN(radAngle))
#define COS_24_8(radAngle) Q_2_14_TO_Q_24_8(COS(radAngle))

#define DEG_TO_SIN(deg) ((int)((((double)(deg)) / 360.0) * SIN_PERIOD))
#define SIN_TO_TURNS(s) ((s) / 4)
#define TURNS_TO_SIN(t) ((t)*4)
#define DEG_TO_TURNS(d) SIN_TO_TURNS(DEG_TO_SIN(d))

// NOTE: Returns a Q_24_8!
#define SIN_DEG(degrees) Q_2_14_TO_Q_24_8(gSineTable[DEG_TO_SIN(degrees)])
#define COS_DEG(degrees) Q_2_14_TO_Q_24_8(gSineTable[DEG_TO_SIN(degrees) + 256])

#define SQUARE(v) ((v) * (v))
#define CUBE(v)   ((v) * (v) * (v))

#ifdef __DREAMCAST__
#include <sh4zam/shz_trig.h>
// Replace table lookups with SH4 FSCA hardware instruction.
// GBA angle units: 0-1023 = full circle, so multiply by π/512 to get radians.
// Output scales match the original macros so all downstream arithmetic is unchanged.
#undef SIN
#undef COS
#undef SIN_24_8
#undef COS_24_8
#undef SIN_DEG
#undef COS_DEG
#define SIN(a)      ((s16)(shz_sinf((float)(a) * (SHZ_F_PI / 512.0f)) * 16384.0f))
#define COS(a)      ((s16)(shz_cosf((float)(a) * (SHZ_F_PI / 512.0f)) * 16384.0f))
#define SIN_24_8(a) ((s32)(shz_sinf((float)(a) * (SHZ_F_PI / 512.0f)) * 256.0f))
#define COS_24_8(a) ((s32)(shz_cosf((float)(a) * (SHZ_F_PI / 512.0f)) * 256.0f))
#define SIN_DEG(d)  ((s32)(shz_sinf_deg((float)(d)) * 256.0f))
#define COS_DEG(d)  ((s32)(shz_cosf_deg((float)(d)) * 256.0f))
#endif

#endif // GUARD_TRIG_H
