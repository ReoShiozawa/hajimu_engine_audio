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
    /* Standalone notification pixels in time: render only in memory; internal
     * PCM gain must never change even the offline engine's master level. */
    float cue[ENG_UI_CLICK_MAX_FRAMES];
    for (int k=0;k<3;k++){
        int n=eng_ui_click(true,k,.25,cue,ENG_UI_CLICK_MAX_FRAMES);
        assert(n==384+k*288 && cue[0]==0 && cue[n-1]==0);
        double energy=0, sum=0;
        for (int i=0;i<n;i++) { assert(isfinite(cue[i]) && fabsf(cue[i])<=.25f); energy+=cue[i]*cue[i]; sum+=cue[i]; }
        assert(energy>0 && sum==0);
    }
    cue[0]=123;
    assert(eng_ui_click(false,0,.25,cue,1)==0 && cue[0]==123);
    assert(eng_ui_click(true,0,0,cue,1)==0 && cue[0]==123);
    assert(eng_ui_click(true,0,.26,cue,1)==-1 && cue[0]==123);
    assert(eng_ui_click(true,0,.25,cue,1)==-1 && cue[0]==123);
    assert(eng_ui_click(true,3,.2,cue,ENG_UI_CLICK_MAX_FRAMES)==-1);
    assert(eng_ui_click(true,0,NAN,cue,ENG_UI_CLICK_MAX_FRAMES)==-1);
    assert(fabsf(eng_audio_get_master_volume(a)-.25f)<1e-6f);
    /* Feed one local PCM buffer through the genuine noDevice graph. The
     * surrounding BGM fixture is silent. Read back memory, not speakers. */
    int frames=eng_ui_click(true,1,.125,cue,ENG_UI_CLICK_MAX_FRAMES);
    ma_audio_buffer local_buffer; ma_sound local_sound;
    ma_audio_buffer_config cfg=ma_audio_buffer_config_init(ma_format_f32,1,(ma_uint64)frames,cue,NULL);
    cfg.sampleRate=48000;
    assert(ma_audio_buffer_init(&cfg,&local_buffer)==MA_SUCCESS);
    assert(ma_sound_init_from_data_source(&a->engine,&local_buffer,
        MA_SOUND_FLAG_NO_SPATIALIZATION,NULL,&local_sound)==MA_SUCCESS);
    assert(ma_sound_start(&local_sound)==MA_SUCCESS);
    float rendered[2048]={0}; ma_uint64 read=0;
    assert(ma_engine_read_pcm_frames(&a->engine,rendered,2048,&read)==MA_SUCCESS && read==2048);
    double peak=0;
    for (int i=0;i<2048;i++) {assert(isfinite(rendered[i]));peak=fmax(peak,fabs(rendered[i]));}
    assert(peak>.001 && peak<=.125*.25+1e-6);
    assert(fabsf(eng_audio_get_master_volume(a)-.25f)<1e-6f);
    ma_sound_uninit(&local_sound); ma_audio_buffer_uninit(&local_buffer);
    eng_audio_destroy(a); ma_audio_buffer_uninit(&buffer);
    puts("offline mixer tests passed");
    return 0;
}
