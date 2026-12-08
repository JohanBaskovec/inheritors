/* Sound effects (src/ui/sfx.ts in the TypeScript game): each sound is a few
 * oscillators and bursts of filtered noise with exponential envelopes, mixed
 * in SDL's audio callback. Also vibration on phones that have it. */
#include "sfx.h"

#include <SDL3/SDL.h>
#include <math.h>

#ifdef SDL_PLATFORM_EMSCRIPTEN
#include <emscripten.h>
#endif

FeelSettings feel_settings = {true, true};

#define RATE 48000
#define VOICES 96
#define MASTER 0.9f
#define FLOOR 0.0001f

enum { WAVE_SINE, WAVE_TRIANGLE, WAVE_SQUARE, WAVE_SAW };
enum { F_LOW, F_HIGH, F_BAND };

typedef struct {
    bool on, noise;
    uint64_t start;
    int len, attack;
    int wave, filter;
    float freq, to, q;
    float fm_freq, fm_depth;
    float gain;
    double phase, fm_phase;
    /* The noise filter: biquad state and coefficients. */
    float b0, b1, b2, a1, a2, x1, x2, y1, y2;
} Voice;

static SDL_AudioStream *stream;
static bool tried;
static Voice voices[VOICES];
static uint64_t clock_;
static uint32_t noise_state = 0x9e3779b9u;
static Uint64 last_played[SND_COUNT];

static float white(void) {
    noise_state ^= noise_state << 13;
    noise_state ^= noise_state >> 17;
    noise_state ^= noise_state << 5;
    return (float)(noise_state & 0xffffff) / (float)0x800000 - 1.0f;
}

static float rnd(void) { return (white() + 1) * 0.5f; }

/* RBJ biquad coefficients for a cutoff, as Web Audio's BiquadFilterNode. */
static void set_filter(Voice *v, float f) {
    float w = 2 * (float)M_PI * fminf(f, RATE * 0.45f) / RATE, cw = cosf(w), sw = sinf(w);
    float alpha = sw / (2 * fmaxf(v->q, 0.0001f));
    float b0, b1, b2, a0 = 1 + alpha, a1 = -2 * cw, a2 = 1 - alpha;
    if (v->filter == F_LOW) b0 = (1 - cw) / 2, b1 = 1 - cw, b2 = (1 - cw) / 2;
    else if (v->filter == F_HIGH) b0 = (1 + cw) / 2, b1 = -(1 + cw), b2 = (1 + cw) / 2;
    else b0 = alpha, b1 = 0, b2 = -alpha;
    v->b0 = b0 / a0, v->b1 = b1 / a0, v->b2 = b2 / a0, v->a1 = a1 / a0, v->a2 = a2 / a0;
}

static float envelope(const Voice *v, int t) {
    if (t < v->attack) return FLOOR * powf(v->gain / FLOOR, (float)t / (float)v->attack);
    int rest = v->len - v->attack;
    return v->gain * powf(FLOOR / v->gain, (float)(t - v->attack) / (float)(rest > 0 ? rest : 1));
}

static float wave_at(int wave, double phase) {
    double p = phase - floor(phase);
    switch (wave) {
    case WAVE_TRIANGLE: return (float)(p < 0.5 ? 4 * p - 1 : 3 - 4 * p);
    case WAVE_SQUARE: return p < 0.5 ? 0.6f : -0.6f;
    case WAVE_SAW: return (float)(2 * p - 1) * 0.7f;
    default: return (float)sin(2 * M_PI * p);
    }
}

static void mix(float *out, int n) {
    for (int i = 0; i < n; i++) out[i] = 0;
    for (int k = 0; k < VOICES; k++) {
        Voice *v = &voices[k];
        if (!v->on) continue;
        for (int i = 0; i < n; i++) {
            int64_t t = (int64_t)(clock_ + (uint64_t)i) - (int64_t)v->start;
            if (t < 0) continue;
            if (t >= v->len) {
                v->on = false;
                break;
            }
            float u = (float)t / (float)v->len;
            float f = v->to > 0 ? v->freq * powf(v->to / v->freq, u) : v->freq;
            float s;
            if (v->noise) {
                if ((t & 63) == 0) set_filter(v, f);
                float x = white();
                s = v->b0 * x + v->b1 * v->x1 + v->b2 * v->x2 - v->a1 * v->y1 - v->a2 * v->y2;
                v->x2 = v->x1, v->x1 = x, v->y2 = v->y1, v->y1 = s;
            } else {
                float fm = 0;
                if (v->fm_depth > 0) {
                    fm = (float)sin(2 * M_PI * v->fm_phase) * v->fm_depth;
                    v->fm_phase += v->fm_freq / RATE;
                }
                s = wave_at(v->wave, v->phase);
                v->phase += (f + fm) / RATE;
            }
            out[i] += s * envelope(v, (int)t);
        }
    }
    /* A soft knee in place of a compressor keeps stacked sounds from clipping. */
    for (int i = 0; i < n; i++) {
        float x = out[i] * MASTER;
        out[i] = x / (1 + fabsf(x));
    }
    clock_ += (uint64_t)n;
}

static void SDLCALL feed(void *userdata, SDL_AudioStream *s, int additional, int total) {
    (void)userdata, (void)total;
    float buf[1024];
    int want = additional / (int)sizeof(float);
    while (want > 0) {
        int n = want < 1024 ? want : 1024;
        mix(buf, n);
        SDL_PutAudioStreamData(s, buf, n * (int)sizeof(float));
        want -= n;
    }
}

void sfx_unlock(void) {
    if (tried || !feel_settings.sound) return;
    tried = true;
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) return;
    SDL_AudioSpec spec = {SDL_AUDIO_F32, 1, RATE};
    stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, feed, NULL);
    if (stream) SDL_ResumeAudioStreamDevice(stream);
}

/* --- Building blocks ------------------------------------------------------------------------- */

typedef struct {
    float freq, to, dur;
    int wave;
    float gain, attack, at;
    float fm_freq, fm_depth;
} ToneOpts;

typedef struct {
    float dur;
    int filter;
    float freq, to, q, gain, attack, at;
} NoiseOpts;

static float base_delay;

static Voice *voice(float at, float dur, float gain, float attack) {
    for (int k = 0; k < VOICES; k++) {
        Voice *v = &voices[k];
        if (v->on) continue;
        *v = (Voice){.on = true};
        v->start = clock_ + (uint64_t)((base_delay + at) * RATE) + 256;
        v->len = (int)(dur * RATE);
        v->attack = (int)((attack > 0 ? attack : 0.005f) * RATE);
        if (v->attack >= v->len) v->attack = v->len / 2;
        v->gain = gain > 0 ? gain : 0.3f;
        return v;
    }
    return NULL;
}

static void tone(ToneOpts o) {
    Voice *v = voice(o.at, o.dur, o.gain, o.attack);
    if (!v) return;
    v->wave = o.wave;
    v->freq = o.freq;
    v->to = o.to > 0 ? fmaxf(1, o.to) : 0;
    v->fm_freq = o.fm_freq, v->fm_depth = o.fm_depth;
}

static void noise(NoiseOpts o) {
    Voice *v = voice(o.at, o.dur, o.gain, o.attack);
    if (!v) return;
    v->noise = true;
    v->filter = o.filter;
    v->freq = o.freq;
    v->to = o.to > 0 ? fmaxf(20, o.to) : 0;
    v->q = o.q > 0 ? o.q : 1;
    set_filter(v, v->freq);
}

#define TONE(...) tone((ToneOpts){__VA_ARGS__})
#define NOISE(...) noise((NoiseOpts){__VA_ARGS__})

static void sound(SoundId id) {
    switch (id) {
    case SND_TAP: TONE(.freq = 880, .to = 660, .dur = 0.05f, .gain = 0.06f); break;
    case SND_UNDO:
        TONE(.freq = 740, .to = 370, .dur = 0.14f, .wave = WAVE_TRIANGLE, .gain = 0.08f);
        NOISE(.dur = 0.12f, .freq = 3000, .to = 800, .gain = 0.04f);
        break;
    case SND_CHOOSE:
        TONE(.freq = 520, .dur = 0.08f, .gain = 0.12f, .wave = WAVE_TRIANGLE);
        TONE(.freq = 780, .dur = 0.12f, .gain = 0.08f, .wave = WAVE_TRIANGLE, .at = 0.05f);
        break;
    case SND_ERROR:
        TONE(.freq = 150, .dur = 0.1f, .gain = 0.12f, .wave = WAVE_SQUARE);
        TONE(.freq = 120, .dur = 0.14f, .gain = 0.12f, .wave = WAVE_SQUARE, .at = 0.12f);
        break;
    case SND_BUILD:
        TONE(.freq = 140, .to = 45, .dur = 0.28f, .gain = 0.55f);
        NOISE(.dur = 0.12f, .freq = 1800, .to = 300, .gain = 0.25f);
        TONE(.freq = 1320, .dur = 0.35f, .gain = 0.07f, .wave = WAVE_TRIANGLE, .at = 0.1f, .fm_freq = 7, .fm_depth = 6);
        break;
    case SND_UPGRADE:
        TONE(.freq = 330, .to = 660, .dur = 0.25f, .gain = 0.15f, .wave = WAVE_TRIANGLE);
        TONE(.freq = 990, .dur = 0.3f, .gain = 0.08f, .wave = WAVE_SQUARE, .at = 0.18f);
        NOISE(.dur = 0.08f, .freq = 4000, .filter = F_HIGH, .gain = 0.12f, .at = 0.18f);
        break;
    case SND_ROAD: NOISE(.dur = 0.18f, .freq = 900, .to = 200, .gain = 0.2f); break;
    case SND_DEMOLISH:
        NOISE(.dur = 0.6f, .freq = 2500, .to = 120, .gain = 0.45f);
        TONE(.freq = 90, .to = 35, .dur = 0.5f, .gain = 0.5f);
        NOISE(.dur = 0.2f, .freq = 600, .filter = F_BAND, .q = 3, .gain = 0.25f, .at = 0.15f);
        break;
    case SND_COINS:
        TONE(.freq = 1568, .dur = 0.12f, .gain = 0.08f, .wave = WAVE_TRIANGLE);
        TONE(.freq = 2093, .dur = 0.2f, .gain = 0.08f, .wave = WAVE_TRIANGLE, .at = 0.07f);
        break;
    case SND_TURN:
        NOISE(.dur = 0.9f, .freq = 200, .to = 1400, .filter = F_BAND, .q = 0.8f, .gain = 0.12f, .attack = 0.4f);
        TONE(.freq = 196, .dur = 1.2f, .gain = 0.12f, .attack = 0.2f);
        TONE(.freq = 392, .dur = 1.4f, .gain = 0.07f, .wave = WAVE_TRIANGLE, .at = 0.5f, .fm_freq = 5, .fm_depth = 3);
        break;
    case SND_CARD:
        TONE(.freq = 659, .dur = 0.5f, .gain = 0.08f, .wave = WAVE_TRIANGLE);
        TONE(.freq = 988, .dur = 0.6f, .gain = 0.05f, .at = 0.08f);
        break;
    case SND_DEATH:
        TONE(.freq = 110, .dur = 2.4f, .gain = 0.3f, .attack = 0.01f);
        TONE(.freq = 220, .dur = 2.4f, .gain = 0.12f, .attack = 0.01f);
        TONE(.freq = 331, .dur = 2.4f, .gain = 0.06f, .attack = 0.01f);
        TONE(.freq = 104, .dur = 2.2f, .gain = 0.15f, .at = 0.9f);
        break;
    case SND_BIRTH: {
        const float f[4] = {784, 988, 1175, 1568};
        for (int k = 0; k < 4; k++) TONE(.freq = f[k], .dur = 0.35f, .gain = 0.08f, .wave = WAVE_TRIANGLE, .at = k * 0.08f);
        break;
    }
    case SND_GAVEL:
        for (int k = 0; k < 2; k++) {
            NOISE(.dur = 0.07f, .freq = 1200, .filter = F_BAND, .q = 4, .gain = 0.4f, .at = k * 0.2f);
            TONE(.freq = 220, .to = 160, .dur = 0.1f, .gain = 0.25f, .wave = WAVE_TRIANGLE, .at = k * 0.2f);
        }
        break;
    case SND_WAR: {
        const float at[3] = {0, 0.25f, 0.42f};
        for (int k = 0; k < 3; k++) {
            TONE(.freq = 80, .to = 40, .dur = 0.35f, .gain = 0.6f, .at = at[k]);
            NOISE(.dur = 0.15f, .freq = 500, .gain = 0.3f, .at = at[k]);
        }
        TONE(.freq = 233, .dur = 0.8f, .gain = 0.08f, .wave = WAVE_SAW, .at = 0.5f);
        TONE(.freq = 349, .dur = 0.8f, .gain = 0.06f, .wave = WAVE_SAW, .at = 0.5f);
        break;
    }
    case SND_RECRUIT:
        TONE(.freq = 100, .to = 60, .dur = 0.18f, .gain = 0.4f);
        NOISE(.dur = 0.05f, .freq = 3000, .filter = F_HIGH, .gain = 0.12f, .at = 0.02f);
        break;
    case SND_PEACE: {
        const float f[3] = {392, 494, 587};
        for (int k = 0; k < 3; k++) TONE(.freq = f[k], .dur = 1.2f, .gain = 0.07f, .wave = WAVE_TRIANGLE, .attack = 0.08f);
        break;
    }
    case SND_CHOP:
        for (int k = 0; k < 2; k++) NOISE(.dur = 0.09f, .freq = 2200, .filter = F_BAND, .q = 2, .gain = 0.35f, .at = k * 0.16f);
        NOISE(.dur = 0.7f, .freq = 600, .to = 150, .gain = 0.2f, .at = 0.3f, .attack = 0.1f);
        break;
    case SND_BURN:
        NOISE(.dur = 1.2f, .freq = 900, .filter = F_BAND, .q = 0.7f, .gain = 0.25f, .attack = 0.15f);
        for (int k = 0; k < 9; k++) NOISE(.dur = 0.03f, .freq = 3000 + k * 300.0f, .filter = F_HIGH, .gain = 0.18f, .at = rnd());
        TONE(.freq = 60, .dur = 1, .gain = 0.2f, .attack = 0.2f);
        break;
    case SND_GROW:
        NOISE(.dur = 0.9f, .freq = 300, .to = 2000, .filter = F_BAND, .q = 1.5f, .gain = 0.12f, .attack = 0.3f);
        TONE(.freq = 147, .to = 220, .dur = 0.9f, .gain = 0.15f, .attack = 0.25f, .fm_freq = 3, .fm_depth = 4);
        break;
    case SND_ORGAN:
        for (int k = 0; k < 5; k++) TONE(.freq = 300 + k * 90.0f, .to = 500 + k * 120.0f, .dur = 0.12f, .gain = 0.08f, .at = k * 0.06f, .fm_freq = 30, .fm_depth = 40);
        TONE(.freq = 110, .dur = 0.6f, .gain = 0.2f, .attack = 0.05f);
        break;
    case SND_OVERGROW:
        TONE(.freq = 55, .to = 40, .dur = 1.2f, .gain = 0.35f, .wave = WAVE_SAW, .attack = 0.15f);
        NOISE(.dur = 1, .freq = 200, .to = 900, .gain = 0.3f, .attack = 0.3f);
        NOISE(.dur = 0.25f, .freq = 1500, .to = 200, .gain = 0.35f, .at = 0.7f);
        break;
    case SND_STORM:
        NOISE(.dur = 1.6f, .freq = 300, .to = 3000, .filter = F_BAND, .q = 2, .gain = 0.3f, .attack = 0.5f);
        NOISE(.dur = 1.2f, .freq = 4000, .to = 600, .filter = F_BAND, .q = 3, .gain = 0.15f, .at = 0.5f);
        break;
    case SND_WHISPER: {
        NOISE(.dur = 1.1f, .freq = 5000, .to = 2500, .filter = F_BAND, .q = 6, .gain = 0.08f, .attack = 0.3f);
        const float f[3] = {1047, 1319, 1568};
        for (int k = 0; k < 3; k++) TONE(.freq = f[k], .dur = 0.9f, .gain = 0.03f, .at = 0.15f * k, .fm_freq = 6, .fm_depth = 8);
        break;
    }
    case SND_HEARTBEAT: {
        const float at[4] = {0, 0.22f, 0.9f, 1.12f};
        for (int k = 0; k < 4; k++) TONE(.freq = 60, .to = 40, .dur = 0.18f, .gain = k % 2 ? 0.4f : 0.6f, .at = at[k]);
        break;
    }
    case SND_ROBOT:
        TONE(.freq = 440, .dur = 0.6f, .gain = 0.12f, .wave = WAVE_SQUARE, .fm_freq = 220, .fm_depth = 300);
        TONE(.freq = 880, .to = 220, .dur = 0.5f, .gain = 0.06f, .wave = WAVE_SAW, .at = 0.2f);
        break;
    case SND_GOAL: {
        const float f[5] = {523, 659, 784, 1047, 1319};
        for (int k = 0; k < 5; k++) TONE(.freq = f[k], .dur = 0.6f, .gain = 0.1f, .wave = WAVE_TRIANGLE, .at = k * 0.11f);
        break;
    }
    case SND_GAMEOVER: {
        const float f[4] = {220, 196, 165, 131};
        for (int k = 0; k < 4; k++) TONE(.freq = f[k], .dur = 1.2f, .gain = 0.15f, .wave = WAVE_TRIANGLE, .at = k * 0.35f);
        break;
    }
    default: break;
    }
}

void sfx_play(SoundId id, float delay) {
    if (!feel_settings.sound || id < 0 || id >= SND_COUNT) return;
    Uint64 now = SDL_GetTicks() + (Uint64)(delay * 1000);
    if (last_played[id] && now - last_played[id] < 60 && now >= last_played[id]) return;
    last_played[id] = now;
    sfx_unlock();
    if (!stream) return;
    SDL_LockAudioStream(stream);
    base_delay = delay;
    sound(id);
    base_delay = 0;
    SDL_UnlockAudioStream(stream);
}

/* --- Vibration --------------------------------------------------------------------------------- */

#ifdef SDL_PLATFORM_ANDROID
static SDL_Haptic *haptic;
static bool haptic_tried;
#endif

void sfx_vibrate(const int *pattern, int n) {
    if (!feel_settings.vibration || n <= 0) return;
#ifdef SDL_PLATFORM_EMSCRIPTEN
    EM_ASM(
        {
            if (!navigator.vibrate) return;
            const p = [];
            for (let k = 0; k < $1; k++) p.push(HEAP32[($0 >> 2) + k]);
            try { navigator.vibrate(p); } catch (e) {}
        },
        pattern, n);
#elif defined(SDL_PLATFORM_ANDROID)
    if (!haptic_tried) {
        haptic_tried = true;
        if (SDL_InitSubSystem(SDL_INIT_HAPTIC)) {
            int count = 0;
            SDL_HapticID *ids = SDL_GetHaptics(&count);
            if (ids && count > 0) haptic = SDL_OpenHaptic(ids[0]);
            SDL_free(ids);
            if (haptic && !SDL_InitHapticRumble(haptic)) SDL_CloseHaptic(haptic), haptic = NULL;
        }
    }
    if (!haptic) return;
    /* One buzz as long as the pattern's on-times, a little stronger for longer patterns. */
    int on = 0;
    for (int k = 0; k < n; k += 2) on += pattern[k];
    SDL_PlayHapticRumble(haptic, n > 1 ? 0.9f : 0.6f, (Uint32)on);
#else
    (void)pattern;
#endif
}

void sfx_quit(void) {
    if (stream) SDL_DestroyAudioStream(stream);
    stream = NULL;
}
