#ifndef PSPMATH_STUB_H
#define PSPMATH_STUB_H
#include <math.h>
static inline float vfpu_cosf(float x) { return cosf(x); }
static inline float vfpu_sinf(float x) { return sinf(x); }
static inline float vfpu_atan2f(float y, float x) { return atan2f(y, x); }
#endif
