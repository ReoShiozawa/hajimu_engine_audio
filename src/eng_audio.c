/**
 * src/eng_audio.c — miniaudio バックエンド実装
 *
 * Copyright (c) 2026 Reo Shiozawa — MIT License
 */

/* miniaudio のみを実装するファイル。他ファイルは include のみ。 */
#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"

#include "eng_audio.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

/* ── 定数 ───────────────────────────────────────────────*/
#define ENG_MAX_BGM  16
#define ENG_MAX_SE   64

/* ── サウンドスロット ────────────────────────────────────*/
typedef struct {
    ma_sound sound;
    bool     used;
    bool     streaming; /* BGM=true, SE=false */
} SoundSlot;

/* ── エンジン本体 ────────────────────────────────────────*/
struct ENG_Audio {
    ma_engine  engine;
    SoundSlot  bgm[ENG_MAX_BGM];
    SoundSlot  se[ENG_MAX_SE];
};

/* helpers */
static SoundSlot* bgm_slot(ENG_Audio* a, ENG_SoundID id) {
    if (!a || id == 0 || id > ENG_MAX_BGM) return NULL;
    SoundSlot* s = &a->bgm[id - 1];
    return s->used ? s : NULL;
}
static SoundSlot* se_slot(ENG_Audio* a, ENG_SoundID id) {
    if (!a || id == 0 || id > ENG_MAX_SE) return NULL;
    SoundSlot* s = &a->se[id - 1];
    return s->used ? s : NULL;
}

/* ── ライフサイクル ─────────────────────────────────────*/
ENG_Audio* eng_audio_create(void) {
    ENG_Audio* a = calloc(1, sizeof(ENG_Audio));
    if (!a) return NULL;
    ma_result r = ma_engine_init(NULL, &a->engine);
    if (r != MA_SUCCESS) {
        fprintf(stderr, "[eng_audio] ma_engine_init 失敗: %s\n", ma_result_description(r));
        free(a);
        return NULL;
    }
    return a;
}

void eng_audio_destroy(ENG_Audio* a) {
    if (!a) return;
    for (int i = 0; i < ENG_MAX_BGM; ++i)
        if (a->bgm[i].used) { ma_sound_uninit(&a->bgm[i].sound); a->bgm[i].used = false; }
    for (int i = 0; i < ENG_MAX_SE; ++i)
        if (a->se[i].used) { ma_sound_uninit(&a->se[i].sound); a->se[i].used = false; }
    ma_engine_uninit(&a->engine);
    free(a);
}

/* ── BGM ────────────────────────────────────────────────*/
ENG_SoundID eng_bgm_load(ENG_Audio* a, const char* path) {
    if (!a || !path) return 0;
    for (int i = 0; i < ENG_MAX_BGM; ++i) {
        if (!a->bgm[i].used) {
            ma_result r = ma_sound_init_from_file(
                &a->engine, path,
                MA_SOUND_FLAG_STREAM | MA_SOUND_FLAG_ASYNC,
                NULL, NULL, &a->bgm[i].sound);
            if (r != MA_SUCCESS) {
                fprintf(stderr, "[eng_audio] BGM読込失敗 '%s': %s\n", path, ma_result_description(r));
                return 0;
            }
            ma_sound_set_looping(&a->bgm[i].sound, MA_TRUE);
            a->bgm[i].used      = true;
            a->bgm[i].streaming = true;
            return (ENG_SoundID)(i + 1);
        }
    }
    fprintf(stderr, "[eng_audio] BGMスロット満杯 (max=%d)\n", ENG_MAX_BGM);
    return 0;
}

void eng_bgm_play(ENG_Audio* a, ENG_SoundID id) {
    SoundSlot* s = bgm_slot(a, id);
    if (s) ma_sound_start(&s->sound);
}
void eng_bgm_stop(ENG_Audio* a, ENG_SoundID id) {
    SoundSlot* s = bgm_slot(a, id);
    if (s) { ma_sound_stop(&s->sound); ma_sound_seek_to_pcm_frame(&s->sound, 0); }
}
void eng_bgm_pause(ENG_Audio* a, ENG_SoundID id) {
    SoundSlot* s = bgm_slot(a, id);
    if (s) ma_sound_stop(&s->sound);
}
void eng_bgm_resume(ENG_Audio* a, ENG_SoundID id) {
    SoundSlot* s = bgm_slot(a, id);
    if (s) ma_sound_start(&s->sound);
}
void eng_bgm_set_loop(ENG_Audio* a, ENG_SoundID id, bool loop) {
    SoundSlot* s = bgm_slot(a, id);
    if (s) ma_sound_set_looping(&s->sound, loop ? MA_TRUE : MA_FALSE);
}
void eng_bgm_set_volume(ENG_Audio* a, ENG_SoundID id, float vol) {
    SoundSlot* s = bgm_slot(a, id);
    if (s) ma_sound_set_volume(&s->sound, vol);
}
void eng_bgm_seek(ENG_Audio* a, ENG_SoundID id, float seconds) {
    SoundSlot* s = bgm_slot(a, id);
    if (!s) return;
    ma_uint32 sr;
    if (!isfinite(seconds) || seconds < 0 ||
        ma_sound_get_data_format(&s->sound, NULL, NULL, &sr, NULL, 0) != MA_SUCCESS) return;
    double frame = (double)seconds * sr;
    if (frame < 0x1p64) ma_sound_seek_to_pcm_frame(&s->sound, (ma_uint64)frame);
}
float eng_bgm_position(ENG_Audio* a, ENG_SoundID id) {
    SoundSlot* s = bgm_slot(a, id);
    if (!s) return 0.0f;
    float pos = 0.0f;
    ma_sound_get_cursor_in_seconds(&s->sound, &pos);
    return pos;
}
bool eng_bgm_is_playing(ENG_Audio* a, ENG_SoundID id) {
    SoundSlot* s = bgm_slot(a, id);
    return s && ma_sound_is_playing(&s->sound);
}
void eng_bgm_free(ENG_Audio* a, ENG_SoundID id) {
    SoundSlot* s = bgm_slot(a, id);
    if (s) { ma_sound_uninit(&s->sound); memset(s, 0, sizeof(*s)); }
}

/* ── SE ─────────────────────────────────────────────────*/
ENG_SoundID eng_se_load(ENG_Audio* a, const char* path) {
    if (!a || !path) return 0;
    for (int i = 0; i < ENG_MAX_SE; ++i) {
        if (!a->se[i].used) {
            ma_result r = ma_sound_init_from_file(
                &a->engine, path, 0, NULL, NULL, &a->se[i].sound);
            if (r != MA_SUCCESS) {
                fprintf(stderr, "[eng_audio] SE読込失敗 '%s': %s\n", path, ma_result_description(r));
                return 0;
            }
            a->se[i].used      = true;
            a->se[i].streaming = false;
            return (ENG_SoundID)(i + 1);
        }
    }
    fprintf(stderr, "[eng_audio] SEスロット満杯 (max=%d)\n", ENG_MAX_SE);
    return 0;
}

void eng_se_play(ENG_Audio* a, ENG_SoundID id) {
    SoundSlot* s = se_slot(a, id);
    if (!s) return;
    ma_sound_seek_to_pcm_frame(&s->sound, 0);
    ma_sound_start(&s->sound);
}
void eng_se_play_vol(ENG_Audio* a, ENG_SoundID id, float vol) {
    SoundSlot* s = se_slot(a, id);
    if (!s) return;
    ma_sound_set_volume(&s->sound, vol);
    ma_sound_seek_to_pcm_frame(&s->sound, 0);
    ma_sound_start(&s->sound);
}
void eng_se_stop(ENG_Audio* a, ENG_SoundID id) {
    SoundSlot* s = se_slot(a, id);
    if (s) { ma_sound_stop(&s->sound); ma_sound_seek_to_pcm_frame(&s->sound, 0); }
}
void eng_se_set_volume(ENG_Audio* a, ENG_SoundID id, float vol) {
    SoundSlot* s = se_slot(a, id);
    if (s) ma_sound_set_volume(&s->sound, vol);
}
void eng_se_set_pitch(ENG_Audio* a, ENG_SoundID id, float pitch) {
    SoundSlot* s = se_slot(a, id);
    if (s) ma_sound_set_pitch(&s->sound, pitch);
}
void eng_se_set_loop(ENG_Audio* a, ENG_SoundID id, bool loop) {
    SoundSlot* s = se_slot(a, id);
    if (s) ma_sound_set_looping(&s->sound, loop ? MA_TRUE : MA_FALSE);
}
bool eng_se_is_playing(ENG_Audio* a, ENG_SoundID id) {
    SoundSlot* s = se_slot(a, id);
    return s && ma_sound_is_playing(&s->sound);
}
void eng_se_free(ENG_Audio* a, ENG_SoundID id) {
    SoundSlot* s = se_slot(a, id);
    if (s) { ma_sound_uninit(&s->sound); memset(s, 0, sizeof(*s)); }
}

/* ── グローバル ─────────────────────────────────────────*/
void eng_audio_set_master_volume(ENG_Audio* a, float vol) {
    if (a) ma_engine_set_volume(&a->engine, vol);
}
float eng_audio_get_master_volume(ENG_Audio* a) {
    return a ? ma_engine_get_volume(&a->engine) : 1.0f;
}

/* ── フェード ────────────────────────────────────────────*/
static bool fade_milliseconds(float seconds, ma_uint64 *ms) {
    double value = (double)seconds * 1000.0;
    /* Leave headroom for miniaudio's milliseconds × sample rate calculation. */
    if (!isfinite(value) || value < 0 || value >= 0x1p64 / UINT32_MAX) return false;
    *ms = (ma_uint64)value;
    return true;
}
void eng_bgm_fade_in(ENG_Audio* a, ENG_SoundID id, float duration) {
    SoundSlot* s = bgm_slot(a, id);
    if (!s) return;
    ma_uint64 ms;
    if (!fade_milliseconds(duration, &ms)) return;
    ma_sound_set_fade_in_milliseconds(&s->sound, 0.0f, 1.0f, ms);
    ma_sound_start(&s->sound);
}

void eng_bgm_fade_out(ENG_Audio* a, ENG_SoundID id, float duration) {
    SoundSlot* s = bgm_slot(a, id);
    if (!s) return;
    ma_uint64 ms;
    if (!fade_milliseconds(duration, &ms)) return;
    /* -1 は「現在の音量から」を意味する */
    ma_sound_set_fade_in_milliseconds(&s->sound, -1.0f, 0.0f, ms);
}

void eng_bgm_crossfade(ENG_Audio* a, ENG_SoundID from_id, ENG_SoundID to_id, float duration) {
    SoundSlot* from = bgm_slot(a, from_id);
    SoundSlot* to   = bgm_slot(a, to_id);
    ma_uint64 ms;
    if (!fade_milliseconds(duration, &ms)) return;
    if (from) {
        ma_sound_set_fade_in_milliseconds(&from->sound, -1.0f, 0.0f, ms);
    }
    if (to) {
        ma_sound_seek_to_pcm_frame(&to->sound, 0);
        /* Fade gain is separate from the track volume set by the caller. */
        ma_sound_set_fade_in_milliseconds(&to->sound, 0.0f, 1.0f, ms);
        ma_sound_start(&to->sound);
    }
}

/* ── パン ────────────────────────────────────────────────*/
void eng_bgm_set_pan(ENG_Audio* a, ENG_SoundID id, float pan) {
    SoundSlot* s = bgm_slot(a, id);
    if (s) ma_sound_set_pan(&s->sound, pan);
}

void eng_se_set_pan(ENG_Audio* a, ENG_SoundID id, float pan) {
    SoundSlot* s = se_slot(a, id);
    if (s) ma_sound_set_pan(&s->sound, pan);
}

/* ── BGM 長さ ────────────────────────────────────────────*/
float eng_bgm_duration(ENG_Audio* a, ENG_SoundID id) {
    SoundSlot* s = bgm_slot(a, id);
    if (!s) return 0.0f;
    float len = 0.0f;
    ma_sound_get_length_in_seconds(&s->sound, &len);
    return len;
}

/* ── SE 長さ ─────────────────────────────────────────────*/
float eng_se_duration(ENG_Audio* a, ENG_SoundID id) {
    SoundSlot* s = se_slot(a, id);
    if (!s) return 0.0f;
    float len = 0.0f;
    ma_sound_get_length_in_seconds(&s->sound, &len);
    return len;
}

/* ── BGM ピッチ ──────────────────────────────────────────*/
void eng_bgm_set_pitch(ENG_Audio* a, ENG_SoundID id, float pitch) {
    SoundSlot* s = bgm_slot(a, id);
    if (s) ma_sound_set_pitch(&s->sound, pitch);
}

/* Non-musical, zero-ended, unpitched transient. Output is caller-owned memory;
 * no audio context is needed and nothing ever reaches a system device here.
 * Adjacent opposite-polarity samples remove DC exactly for each envelope pair. */
int eng_ui_click(bool enabled, int kind, double gain, float *pcm, size_t capacity) {
    static const unsigned int count[] = {384, 672, 960};
    if (kind < 0 || kind > 2 || !isfinite(gain) || gain < 0.0 || gain > 0.25) return -1;
    if (!enabled || gain == 0.0) return 0;
    unsigned int n = count[kind];
    if (!pcm || capacity < n) return -1;
    uint32_t noise = UINT32_C(0x6d2b79f5) + (uint32_t)kind;
    for (unsigned int i=0; i<n; i+=2) {
        noise ^= noise << 13; noise ^= noise >> 17; noise ^= noise << 5;
        const double t = (double)i/(double)(n-2);
        const double envelope = 4.0*t*(1.0-t);
        const double bipolar = 2.0*((double)(noise >> 8)/16777215.0)-1.0;
        pcm[i]=(float)(gain*envelope*bipolar);
        pcm[i+1]=-pcm[i];
    }
    return (int)n;
}
