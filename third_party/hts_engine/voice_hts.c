/* PM2X: a small door to the HTS engine, and the audio output it expects. */
#include "HTS_hidden.h"
#include "voice_hts.h"

const void *hts_memory_voice = NULL;
size_t hts_memory_voice_size = 0;

static HTS_Engine engine;
static voice_sink sink;
static void *sink_user;
static short block[240];
static int filled, odd;
static float before[6];

void HTS_Audio_initialize(HTS_Audio * audio) { memset(audio, 0, sizeof *audio); }
void HTS_Audio_set_parameter(HTS_Audio * audio, size_t frequency, size_t size) { (void) audio; (void) frequency; (void) size; }
static void send(void) {
   if (filled && sink(sink_user, block, filled) == 0) engine.condition.stop = TRUE;
   filled = 0;
}
/* 48000 numbers a second come in, 24000 go out: every second one, after a filter
   that takes away what 24000 cannot hold. */
void HTS_Audio_write(HTS_Audio * audio, short value) {
   float x;
   (void) audio;
   if ((odd ^= 1)) {
      x = 0.5F * before[2] + 0.28125F * (before[1] + before[3]) - 0.03125F * (before[5] + value);
      block[filled++] = (short) (x > 32767 ? 32767 : x < -32768 ? -32768 : x);
      if (filled == (int) (sizeof block / sizeof block[0])) send();
   }
   memmove(before + 1, before, 5 * sizeof before[0]);
   before[0] = value;
}
void HTS_Audio_flush(HTS_Audio * audio) { (void) audio; send(); }
void HTS_Audio_clear(HTS_Audio * audio) { (void) audio; }

int voice_open(const void *data, unsigned long size) {
   char name[] = HTS_MEMORY_VOICE, *names[1];
   names[0] = name;
   hts_memory_voice = data;
   hts_memory_voice_size = size;
   HTS_Engine_initialize(&engine);
   if (HTS_Engine_load(&engine, names, 1) != TRUE) return 0;
   HTS_Engine_set_audio_buff_size(&engine, 1);
   HTS_Engine_set_speed(&engine, 1.1F);
   return HTS_Engine_get_sampling_frequency(&engine) == 48000;
}
int voice_speak(char **labels, int count, voice_sink to, void *user) {
   int done;
   sink = to;
   sink_user = user;
   filled = odd = 0;
   memset(before, 0, sizeof before);
   engine.condition.stop = FALSE;
   done = HTS_Engine_synthesize_from_strings(&engine, labels, count) == TRUE;
   HTS_Engine_refresh(&engine);
   return done;
}
void voice_volume(int decibels) { HTS_Engine_set_volume(&engine, (float) decibels); }
