// Sound effects and looping music, mixed by SDL.
#include <SDL3/SDL.h>

#include "engine.h"

enum { MAX_SOUNDS = 256, VOICES = 16, RATE = 48000 };

typedef struct { Uint8 *data; Uint32 len; } Sound;   // mono float, RATE

static const SDL_AudioSpec format = { SDL_AUDIO_F32, 1, RATE };
static Sound sounds[MAX_SOUNDS];
static int sound_count = 1;               // 0 is the invalid sound
static SDL_AudioDeviceID device;
static bool no_device;
static SDL_AudioStream *voices[VOICES], *music;
static IsoSound music_sound;

static IsoSound add(Uint8 *data, int len)
{
    if (sound_count == MAX_SOUNDS) {
        SDL_Log("iso: more than %d sounds", MAX_SOUNDS - 1);
        SDL_free(data);
        return 0;
    }
    sounds[sound_count] = (Sound){ data, (Uint32)len };
    return sound_count++;
}

IsoSound iso_sound(const char *path)
{
    SDL_AudioSpec spec;
    Uint8 *raw = NULL, *data = NULL;
    Uint32 raw_len = 0;
    int len = 0;
    bool ok = SDL_LoadWAV(path, &spec, &raw, &raw_len);
    if (!ok && SDL_GetBasePath()) {
        char *full = NULL;
        if (SDL_asprintf(&full, "%s%s", SDL_GetBasePath(), path) > 0)
            ok = SDL_LoadWAV(full, &spec, &raw, &raw_len);
        SDL_free(full);
    }
    ok = ok && SDL_ConvertAudioSamples(&spec, raw, (int)raw_len, &format, &data, &len);
    SDL_free(raw);
    if (!ok) {
        SDL_Log("iso: cannot load %s: %s", path, SDL_GetError());
        return 0;
    }
    return add(data, len);
}

IsoSound iso_tone(float from_hz, float to_hz, float seconds)
{
    int n = (int)(SDL_clamp(seconds, 0.01f, 10.0f) * RATE);
    float *s = SDL_malloc((size_t)n * sizeof *s), phase = 0;
    if (!s)
        return 0;
    for (int i = 0; i < n; i++) {
        float t = (float)i / (float)n;
        phase += (from_hz + (to_hz - from_hz) * t) / RATE;
        phase -= SDL_floorf(phase);
        s[i] = (phase < 0.5f ? 0.25f : -0.25f) * (1 - t) * SDL_min(1, (float)i / 100);
    }
    return add((Uint8 *)s, n * (int)sizeof *s);
}

// The device is opened by the first sound, so silent games never need one.
static bool ready(IsoSound s)
{
    if (s <= 0 || s >= sound_count || no_device)
        return false;
    if (device)
        return true;
    if (SDL_InitSubSystem(SDL_INIT_AUDIO))
        device = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, NULL);
    if (!device) {
        SDL_Log("iso: no sound: %s", SDL_GetError());
        no_device = true;
    }
    return device != 0;
}

static SDL_AudioStream *open_stream(void)
{
    SDL_AudioStream *s = SDL_CreateAudioStream(&format, NULL);
    if (s && !SDL_BindAudioStream(device, s)) {
        SDL_DestroyAudioStream(s);
        s = NULL;
    }
    return s;
}

void iso_play(IsoSound s, float volume)
{
    if (!ready(s))
        return;
    for (int i = 0; i < VOICES; i++) {
        if (!voices[i] && !(voices[i] = open_stream()))
            return;
        if (SDL_GetAudioStreamAvailable(voices[i]) > 0)
            continue;
        SDL_SetAudioStreamGain(voices[i], SDL_clamp(volume, 0, 1));
        SDL_PutAudioStreamData(voices[i], sounds[s].data, (int)sounds[s].len);
        SDL_FlushAudioStream(voices[i]);
        return;
    }
}

void iso_music(IsoSound s, float volume)
{
    if (s != music_sound && music)
        SDL_ClearAudioStream(music);
    music_sound = 0;
    if (!ready(s) || (!music && !(music = open_stream())))
        return;
    SDL_SetAudioStreamGain(music, SDL_clamp(volume, 0, 1));
    music_sound = s;
}

void audio_update(void)
{
    // Keep at least half a second queued.
    if (music_sound && sounds[music_sound].len)
        while (SDL_GetAudioStreamQueued(music) < RATE * 2)
            if (!SDL_PutAudioStreamData(music, sounds[music_sound].data, (int)sounds[music_sound].len))
                break;
}

void audio_quit(void)
{
    for (int i = 0; i < VOICES; i++) {
        SDL_DestroyAudioStream(voices[i]);
        voices[i] = NULL;
    }
    SDL_DestroyAudioStream(music);
    music = NULL;
    music_sound = 0;
    if (device)
        SDL_CloseAudioDevice(device);
    device = 0;
    no_device = false;
    for (int i = 1; i < sound_count; i++)
        SDL_free(sounds[i].data);
    sound_count = 1;
}
