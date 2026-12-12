/* OpenAL Soft output for the existing Cataclysm PCM mixer. Worker-thread only. */
#ifndef CAT_OPENAL_H
#define CAT_OPENAL_H
#define CAT_AUDIO_FRAMES 256
#define CAT_AUDIO_BUFFERS 16
typedef int (*catAudioMixFn)(short *samples, void *user);
int catAudioOpen(int sampleRate);
int catAudioPump(catAudioMixFn mix, void *user);
int catAudioReset(void);
void catAudioClose(void);
const char *catAudioError(void);
const char *catAudioDevice(void);
#endif
