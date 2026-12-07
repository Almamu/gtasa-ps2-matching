/* <math.h> for Metrowerks: the PS2 SDK's (newlib's) is written for gcc (sqrtf is __builtin_sqrtf in C++).
   Plain declarations of what the game uses. */
#ifndef MATH_H
#define MATH_H

#ifdef __cplusplus
extern "C" {
#endif
extern double sqrt(double), sin(double), cos(double), tan(double), asin(double), acos(double), atan(double);
extern double atan2(double, double), pow(double, double), exp(double), log(double), log10(double);
extern double floor(double), ceil(double), fabs(double), fmod(double, double), ldexp(double, int);
extern double frexp(double, int *), modf(double, double *);
extern float sqrtf(float), sinf(float), cosf(float), tanf(float), asinf(float), acosf(float), atanf(float);
extern float atan2f(float, float), powf(float, float), expf(float), logf(float), log10f(float);
extern float floorf(float), ceilf(float), fabsf(float), fmodf(float, float), ldexpf(float, int);
#ifdef __cplusplus
}
#endif

#define HUGE_VAL (__builtin_huge_val())
#define M_PI 3.14159265358979323846

#endif
