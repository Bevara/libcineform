/*
 * Symbols the CineForm SDK imports and that no solver, or only the full one,
 * provides. A side module whose imports cannot all be resolved fails to load,
 * or fails on the first call of the missing function. Defined here, the
 * module loads under every solver, mm_solver_minimal_1.0.1
 * included.
 *
 * None of them is on the path this filter takes - YUV 4:2:2, RGB 4:4:4 and
 * RGBA 4:4:4:4 decoded to RG48 - and the decoded pictures do not depend on
 * them: the wasm build gives the same bytes as a native one on every test
 * signal (test_signals/tools/check_cfhd_samples.py).
 */
#include <math.h>
#include <stdint.h>
#include <stdlib.h>

/* WarpLib (lens correction) and the 3D/stereo paths: the solvers export the
 * double versions only. */
float sinf(float x) { return (float)sin(x); }
float cosf(float x) { return (float)cos(x); }
float tanf(float x) { return (float)tan(x); }
float asinf(float x) { return (float)asin(x); }
float acosf(float x) { return (float)acos(x); }
float atanf(float x) { return (float)atan(x); }
float atan2f(float y, float x) { return (float)atan2(y, x); }

/* rand: the noise added to Bayer output (bayer.c); a plain LCG will do. */
static uint32_t cfhd_seed = 1;
int rand(void)
{
	cfhd_seed = cfhd_seed * 1103515245u + 12345u;
	return (int)((cfhd_seed >> 16) & 0x7fff);
}

/* the SDK's timing and character classes, and the thread affinity calls that
 * the inline pool (cineform.patch) never reaches */
long clock(void) { return 0; }
int usleep(unsigned int usec) { (void)usec; return 0; }
int isalpha(int c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); }
unsigned long pthread_self(void) { return 1; }

/* SampleDecoder.cpp throws for an output format it does not know; this
 * filter only asks for RG48. No solver exports __cxa_throw: an exception
 * would abort the module instead of coming back as an error code. */
void __cxa_throw(void *thrown, void *type, void (*destructor)(void *))
{
	(void)thrown; (void)type; (void)destructor;
	abort();
}
