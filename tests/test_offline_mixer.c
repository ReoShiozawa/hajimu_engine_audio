#ifdef NDEBUG
#undef NDEBUG
#endif
/* No sound device is opened. Exercise the same mixer as the package. */
#include "../src/eng_audio.c"
#include <assert.h>
#include <stdio.h>

int main(void) {
    ENG_Audio *a = calloc(1, sizeof(*a));
    assert(a);
    ma_engine_config config = ma_engine_config_init();
    config.noDevice = MA_TRUE; config.channels = 1; config.sampleRate = 48000;
    assert(ma_engine_init(&config, &a->engine) == MA_SUCCESS);
    eng_audio_set_master_volume(a,0.25f);
    assert(fabsf(eng_audio_get_master_volume(a)-0.25f)<0.0001f);
    static float pcm[44100];
    ma_audio_buffer buffer;
    ma_audio_buffer_config data = ma_audio_buffer_config_init(ma_format_f32,1,44100,pcm,NULL);
    data.sampleRate = 22050;
    assert(ma_audio_buffer_init(&data, &buffer)==MA_SUCCESS);
    assert(ma_sound_init_from_data_source(&a->engine,&buffer,0,NULL,&a->bgm[0].sound)==MA_SUCCESS);
    a->bgm[0].used = true;
    eng_bgm_seek(a,1,0.5f);
    assert(ma_atomic_load_64(&a->bgm[0].sound.seekTarget) == 11025);
    eng_bgm_set_volume(a,1,0.5f);
    eng_bgm_crossfade(a,0,1,0.1f);
    assert(ma_sound_get_volume(&a->bgm[0].sound)==0.5f);
    eng_audio_destroy(a); ma_audio_buffer_uninit(&buffer);
    puts("offline mixer tests passed");
    return 0;
}
