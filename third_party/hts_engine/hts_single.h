/* PM2X: the whole engine calculates in single precision here. The 3DS does that much
   faster, and the voice file holds single precision anyway. */
#ifndef HTS_SINGLE_H
#define HTS_SINGLE_H
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define double float
#define exp expf
#define log logf
#define sqrt sqrtf
#define pow powf
#define cos cosf
#define sin sinf
#define fabs fabsf
#define floor floorf
#define ceil ceilf
/* The voice comes from memory: HTS_ModelSet_load opens this name there. */
#define HTS_MEMORY_VOICE "(memory)"
#ifdef __cplusplus
extern "C" {
#endif
extern const void *hts_memory_voice;
extern size_t hts_memory_voice_size;
#ifdef __cplusplus
}
#endif
#endif
