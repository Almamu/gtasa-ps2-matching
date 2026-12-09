/* <math.h> for Metrowerks: the PS2 SDK's (newlib's) is written for gcc (sqrtf is __builtin_sqrtf in C++). The same
   functions, declared plainly, under newlib's include guard so its header never loads on top of this one (MSL's
   <cmath> includes <math.h> too, and wants the C99 names newlib has). */
#ifndef _MATH_H_
#define _MATH_H_

#ifdef __cplusplus
extern "C" {
#endif

extern double sqrt(double), sin(double), cos(double), tan(double), asin(double), acos(double), atan(double);
extern double atan2(double, double), pow(double, double), exp(double), log(double), log10(double);
extern double sinh(double), cosh(double), tanh(double);
extern double floor(double), ceil(double), fabs(double), fmod(double, double), ldexp(double, int);
extern double frexp(double, int *), modf(double, double *), hypot(double, double), cbrt(double);
extern double rint(double), copysign(double, double), infinity(void), nan(void);
extern int finite(double), isnan(double), isinf(double);

extern float sqrtf(float), sinf(float), cosf(float), tanf(float), asinf(float), acosf(float), atanf(float);
extern float atan2f(float, float), powf(float, float), expf(float), logf(float), log10f(float);
extern float sinhf(float), coshf(float), tanhf(float);
extern float floorf(float), ceilf(float), fabsf(float), fmodf(float, float), ldexpf(float, int);
extern float frexpf(float, int *), modff(float, float *), hypotf(float, float), cbrtf(float);
extern float rintf(float), copysignf(float, float), infinityf(void), nanf(void);
extern int finitef(float), isnanf(float), isinff(float);

#ifdef __cplusplus
}
#endif

#ifndef HUGE_VAL
/* newlib's, for compilers without gcc's builtins */
union __dmath
{
    unsigned int i[2];
    double d;
};
#ifdef __cplusplus
extern "C" {
#endif
extern const union __dmath __infinity[];
#ifdef __cplusplus
}
#endif
#define HUGE_VAL (__infinity[0].d)
#endif
/* fabsf is Metrowerks' intrinsic in the game: it has no fabsf function, and CStats::UpdateStatsWhenCycling (2d7af0)
   takes the gas pedal's abs.s in place */
#define fabsf(x) __s_abs(x)
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#endif
