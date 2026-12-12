#include <stdio.h>
#include <string.h>
#pragma pack(push, 8)
#include <AL/al.h>
#include <AL/alc.h>
#pragma pack(pop)
#include "cat_openal.h"

static ALCdevice *device;
static ALCcontext *context;
static ALuint source, buffers[CAT_AUDIO_BUFFERS], available[CAT_AUDIO_BUFFERS];
static int availableCount, rate, started;
static char errorText[192], deviceText[256];

static int catAudioCheck(const char *operation)
{
    ALenum error = alGetError();
    if (error == AL_NO_ERROR) return 0;
    snprintf(errorText, sizeof(errorText), "%s: OpenAL error 0x%04x", operation, error);
    return -1;
}
const char *catAudioError(void) { return errorText; }
const char *catAudioDevice(void) { return deviceText; }

void catAudioClose(void)
{
    if (context) {
        if (source) { alSourceStop(source); alDeleteSources(1, &source); }
        if (buffers[0]) alDeleteBuffers(CAT_AUDIO_BUFFERS, buffers);
        alcMakeContextCurrent(NULL);
        alcDestroyContext(context);
    }
    if (device) alcCloseDevice(device);
    device = NULL; context = NULL; source = 0;
    memset(buffers, 0, sizeof(buffers));
    availableCount = 0; started = 0;
}

int catAudioOpen(int sampleRate)
{
    const char *name;
    if (device || context) {
        snprintf(errorText, sizeof(errorText), "OpenAL output is already open");
        return -1;
    }
    errorText[0] = 0;
    device = alcOpenDevice(NULL);
    if (!device) {
        snprintf(errorText, sizeof(errorText), "Cannot open the default OpenAL playback device");
        return -1;
    }
    context = alcCreateContext(device, NULL);
    if (!context || !alcMakeContextCurrent(context)) {
        snprintf(errorText, sizeof(errorText), "Cannot create/activate OpenAL context (0x%04x)", alcGetError(device));
        catAudioClose(); return -1;
    }
    name = alcGetString(device, ALC_DEVICE_SPECIFIER);
    snprintf(deviceText, sizeof(deviceText), "%s", name ? name : "default");
    rate = sampleRate;
    alGenSources(1, &source);
    if (catAudioCheck("create source")) { catAudioClose(); return -1; }
    alGenBuffers(CAT_AUDIO_BUFFERS, buffers);
    if (catAudioCheck("create buffers")) { catAudioClose(); return -1; }
    /* The game has already mixed stereo and applied distance/panning. */
    alSourcei(source, AL_SOURCE_RELATIVE, AL_TRUE);
    alSourcef(source, AL_ROLLOFF_FACTOR, 0.0f);
    alSourcef(source, AL_GAIN, 1.0f);
    if (catAudioCheck("configure source")) { catAudioClose(); return -1; }
    memcpy(available, buffers, sizeof(buffers));
    availableCount = CAT_AUDIO_BUFFERS; started = 0;
    return 0;
}

int catAudioReset(void)
{
    alSourceStop(source);
    alSourcei(source, AL_BUFFER, 0);
    if (catAudioCheck("clear queue")) return -1;
    memcpy(available, buffers, sizeof(buffers));
    availableCount = CAT_AUDIO_BUFFERS; started = 0;
    return 0;
}

int catAudioPump(catAudioMixFn mix, void *user)
{
    ALint processed, state;
    ALuint buffer;
    short pcm[CAT_AUDIO_FRAMES * 2];
    alGetSourcei(source, AL_BUFFERS_PROCESSED, &processed);
    if (catAudioCheck("query processed buffers")) return -1;
    while (processed-- > 0) {
        alSourceUnqueueBuffers(source, 1, &buffer);
        if (catAudioCheck("unqueue buffer")) return -1;
        available[availableCount++] = buffer;
    }
    while (availableCount > 0) {
        buffer = available[--availableCount];
        if (mix(pcm, user) != 0) {
            snprintf(errorText, sizeof(errorText), "Game PCM mixer failed"); return -1;
        }
        alBufferData(buffer, AL_FORMAT_STEREO16, pcm, sizeof(pcm), rate);
        if (catAudioCheck("upload PCM")) return -1;
        alSourceQueueBuffers(source, 1, &buffer);
        if (catAudioCheck("queue buffer")) return -1;
    }
    alGetSourcei(source, AL_SOURCE_STATE, &state);
    if (catAudioCheck("query source state")) return -1;
    /* A stopped streaming source needs an explicit restart after underrun. */
    if (!started || state != AL_PLAYING) {
        alSourcePlay(source);
        if (catAudioCheck("start playback")) return -1;
        started = 1;
    }
    return 0;
}
