/* PM2X: see voice_hts.c. */
#ifndef VOICE_HTS_H
#define VOICE_HTS_H
#ifdef __cplusplus
extern "C" {
#endif
/* 24000 numbers a second. Returns 0 to stop. */
typedef int (*voice_sink)(void *user, const short *samples, int count);
int voice_open(const void *data, unsigned long size); /* data must stay */
int voice_speak(char **labels, int count, voice_sink sink, void *user);
void voice_volume(int decibels);
#ifdef __cplusplus
}
#endif
#endif
