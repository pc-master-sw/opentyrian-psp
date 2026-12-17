#include <inttypes.h>
#include "port_platform.h"
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "controls.h"
#include "text_input.h"
#ifdef NATIVE_SELFTEST
#include "scenario.h"
#include "probe_path_vectors.h"
#endif
#ifdef __PSP__
#include <pspkernel.h>
#ifdef NATIVE_TYRIAN_2000
#include <psppower.h>
PSP_MODULE_INFO("OpenTyrian2000",0,3,0);
#else
PSP_MODULE_INFO("DOS2PSP Tyrian",0,2,0);
#endif
PSP_MAIN_THREAD_ATTR(PSP_THREAD_ATTR_USER);
PSP_HEAP_SIZE_KB(18000);
#endif
extern int tyrian_main(int argc,char **argv);
extern int __real_SDL_PollEvent(SDL_Event *event);
extern void native_tyrian_capture(void);
extern bool native_tyrian_storage_probe(void);
extern uint64_t native_tyrian_palette_updates(void);
#ifdef NATIVE_SELFTEST
extern uint64_t native_tyrian_palette_verified_colors(void);
#endif
static unsigned frames, colorful_frames, test_step, gameplay_frames;
static unsigned simulation_steps;
static bool gameplay;
static bool testing, ready;
static unsigned audio_callbacks, audio_nonzero;
static SDL_AudioDeviceID engine_audio;
static SDL_AudioSpec engine_audio_spec;
#if defined(__PSP__) && defined(NATIVE_TYRIAN_2000)
static struct {
    uint64_t started, last, interval_total, interval_max, present_total, present_max, mix_max;
    uint32_t last_step, frames, intervals, late_frames, long_frames, spike_count;
    uint32_t spike_ms[32];
    uint32_t first_sdl_tick;
} flight_perf;
static bool flight_perf_written;

void native_tyrian_present_timing(uint64_t started)
{
    if (simulation_steps == flight_perf.last_step) return;

    const uint64_t now = port_platform_ticks_us();
    const uint64_t present = now - started;
    if (!flight_perf.started) {
        flight_perf.started = now;
        flight_perf.first_sdl_tick = SDL_GetTicks();
    }
    ++flight_perf.frames;
    flight_perf.present_total += present;
    if (present > flight_perf.present_max) flight_perf.present_max = present;

    if (flight_perf.last && simulation_steps == flight_perf.last_step + 1) {
        const uint64_t interval = now - flight_perf.last;
        ++flight_perf.intervals;
        flight_perf.interval_total += interval;
        if (interval > flight_perf.interval_max) flight_perf.interval_max = interval;
        if (interval >= 40000) ++flight_perf.late_frames;
        if (interval >= 50000) {
            ++flight_perf.long_frames;
            if (flight_perf.spike_count < sizeof(flight_perf.spike_ms) / sizeof(flight_perf.spike_ms[0]))
                flight_perf.spike_ms[flight_perf.spike_count++] = (now - flight_perf.started) / 1000;
        }
    }
    flight_perf.last = now;
    flight_perf.last_step = simulation_steps;
}

static void write_flight_perf(void)
{
    if (!flight_perf.frames || flight_perf_written) return;

    PortStats audio;
    port_platform_get_stats(&audio);
    FILE *report = fopen("TYRPERF.LOG", "w");
    if (!report) return;

    fprintf(report, "OpenTyrian2000 PSP - integer deadlines\nCPU_MHZ=%d BUS_MHZ=%d\n",
            scePowerGetCpuClockFrequencyInt(), scePowerGetBusClockFrequencyInt());
    fprintf(report, "FIRST_SDL_TICK_MS=%" PRIu32 "\n", flight_perf.first_sdl_tick);
    fprintf(report, "FLIGHT_FRAMES=%" PRIu32 " INTERVALS=%" PRIu32 " TOTAL_INTERVAL_US=%" PRIu64
            " MAX_INTERVAL_US=%" PRIu64 " INTERVALS_GE_40MS=%" PRIu32 " INTERVALS_GE_50MS=%" PRIu32 "\n",
            flight_perf.frames, flight_perf.intervals, flight_perf.interval_total,
            flight_perf.interval_max, flight_perf.late_frames, flight_perf.long_frames);
    fprintf(report, "TOTAL_PRESENT_US=%" PRIu64 " MAX_PRESENT_US=%" PRIu64 " MAX_MIX_BLOCK_US=%" PRIu64 "\n",
            flight_perf.present_total, flight_perf.present_max, flight_perf.mix_max);
    fprintf(report, "SESSION_PCM_FRAMES=%" PRIu64 " SESSION_PCM_UNDERRUNS=%" PRIu64 "\n",
            audio.audio_played, audio.audio_underruns);
    fputs("LONG_FRAME_TIMES_MS=", report);
    for (unsigned i = 0; i < flight_perf.spike_count; ++i)
        fprintf(report, "%s%" PRIu32, i ? "," : "", flight_perf.spike_ms[i]);
    fputc('\n', report);
    flight_perf_written = fclose(report) == 0;
}
#endif
#ifdef __PSP__
static bool mixer_paused=true;
enum { NATIVE_AUDIO_HANDLE=0xd052 };
static void audio_pump(void) {
    if(!engine_audio || mixer_paused) return;
    PortStats stats; port_platform_get_stats(&stats);
    /* Main thread owns engine state and mixing. The native PSP worker only
     * consumes stereo PCM, never touches the game/OPL globals. */
    for(int block=0;block<3 && stats.audio_queued<3072;++block) {
        Sint16 mono[512], stereo[1024*2];
#ifdef NATIVE_TYRIAN_2000
        const uint64_t mix_start = port_platform_ticks_us();
#endif
        engine_audio_spec.callback(engine_audio_spec.userdata,(Uint8*)mono,sizeof(mono));
#ifdef NATIVE_TYRIAN_2000
        const uint64_t mix_time = port_platform_ticks_us() - mix_start;
        if (gameplay && mix_time > flight_perf.mix_max) flight_perf.mix_max = mix_time;
#endif
        ++audio_callbacks;
        bool nonzero=false;
        for(int i=0;i<512;++i) {
            if(mono[i]) nonzero=true;
            stereo[4*i]=stereo[4*i+1]=stereo[4*i+2]=stereo[4*i+3]=mono[i];
        }
        if(nonzero) ++audio_nonzero;
        if(port_platform_audio_push_s16(stereo,1024)!=1024) break;
        port_platform_get_stats(&stats);
    }
}
void __wrap_SDL_LockAudioDevice(SDL_AudioDeviceID device) { (void)device; }
void __wrap_SDL_UnlockAudioDevice(SDL_AudioDeviceID device) { (void)device; }
void __wrap_SDL_PauseAudioDevice(SDL_AudioDeviceID device,int pause) {
    if(device==NATIVE_AUDIO_HANDLE) mixer_paused=pause!=0;
}
void __wrap_SDL_CloseAudioDevice(SDL_AudioDeviceID device) {
    if(device==NATIVE_AUDIO_HANDLE) { mixer_paused=true; engine_audio=0; }
}
void __wrap_SDL_Delay(Uint32 ms) {
    uint64_t end=port_platform_ticks_us()+(uint64_t)ms*1000;
    do { audio_pump(); uint64_t now=port_platform_ticks_us(); if(now>=end) break;
      port_platform_sleep_us((uint32_t)((end-now)>5000?5000:end-now));
    } while(port_platform_ticks_us()<end);
}
#else
static void audio_pump(void) { }
#endif
void native_tyrian_audio_tick(void) { audio_pump(); }
unsigned native_tyrian_audio_callbacks(void) {
    if(engine_audio) SDL_LockAudioDevice(engine_audio);
    unsigned count=audio_callbacks;
    if(engine_audio) SDL_UnlockAudioDevice(engine_audio);
    return count;
}
extern void __real_JE_main(void);
extern void __real_JE_mainGamePlayerFunctions(void);
extern SDL_AudioDeviceID __real_SDL_OpenAudioDevice(const char*,int,const SDL_AudioSpec*,SDL_AudioSpec*,int);
void __wrap_JE_main(void) {
    gameplay=true;
#ifdef NATIVE_SELFTEST
    native_scenario_gameplay(true);
#endif
    __real_JE_main(); gameplay=false;
#ifdef NATIVE_SELFTEST
    native_scenario_gameplay(false);
#endif
}
void __wrap_JE_mainGamePlayerFunctions(void) {
    ++simulation_steps; __real_JE_mainGamePlayerFunctions();
#ifdef NATIVE_SELFTEST
    native_scenario_simulation();
#endif
}
#ifndef __PSP__
static void audio_probe(void *context,Uint8 *stream,int length) {
    (void)context; engine_audio_spec.callback(engine_audio_spec.userdata,stream,length);
    ++audio_callbacks;
    for(int i=0;i<length;++i) if(stream[i]) { ++audio_nonzero; break; }
}
#endif
SDL_AudioDeviceID __wrap_SDL_OpenAudioDevice(const char *device,int capture,const SDL_AudioSpec *want,SDL_AudioSpec *got,int changes) {
#ifdef __PSP__
    (void)changes;
    if(device || capture || !want || !got || !want->callback || want->channels!=1 || want->format!=AUDIO_S16SYS || engine_audio) {
      SDL_SetError("DOS2PSP mixer requires one mono S16 playback stream"); return 0;
    }
    engine_audio_spec=*want; engine_audio_spec.freq=22050; engine_audio_spec.samples=512;
#ifdef NATIVE_TYRIAN_MUSIC_OFF
    /* Functional PSP fallback: sample effects/voices stay enabled. Exact OPL
     * music remains available in the separate experimental music build. */
    extern bool music_disabled; music_disabled=true;
#endif
    engine_audio_spec.size=1024; engine_audio_spec.silence=0;
    *got=engine_audio_spec; engine_audio=NATIVE_AUDIO_HANDLE; mixer_paused=true; return engine_audio;
#else
    SDL_AudioSpec spec=*want;
    if(!testing) return __real_SDL_OpenAudioDevice(device,capture,&spec,got,changes);
    engine_audio_spec=spec; spec.callback=audio_probe;
    engine_audio=__real_SDL_OpenAudioDevice(device,capture,&spec,got,changes); return engine_audio;
#endif
}
static uint64_t start;
#ifdef __PSP__
static uint32_t last_buttons;
#endif
static void keyboard_event(SDL_Event *event,SDL_Scancode scan,bool down) {
    memset(event,0,sizeof(*event)); event->type=down?SDL_KEYDOWN:SDL_KEYUP;
    event->key.state=down?SDL_PRESSED:SDL_RELEASED;
    event->key.keysym.scancode=scan; event->key.keysym.sym=SDL_GetKeyFromScancode(scan);
}
int __wrap_SDL_PollEvent(SDL_Event *event) {
    audio_pump();
    int text=native_tyrian_text_event(event); if(text) return text>0;
#ifdef __PSP__
    if(ready) {
        PortInput input;
        if(port_platform_poll_input(&input)) {
            if(input.quit) {
#ifdef NATIVE_TYRIAN_2000
                write_flight_perf();
#endif
                memset(event,0,sizeof(*event)); event->type=SDL_QUIT; return 1;
            }
            if(native_tyrian_key_transition(native_tyrian_text_buttons(input.held),&last_buttons,event)) return 1;
        }
    }
#endif
#ifdef NATIVE_SELFTEST
    if(testing && ready && native_scenario_active()) {
        if(native_scenario_poll(event)) { ++test_step; return 1; }
        return __real_SDL_PollEvent(event);
    }
#endif
    uint64_t event_at=2000000+(uint64_t)(test_step/2)*1400000+(test_step%2)*80000;
    if(testing && ready && test_step<12 && port_platform_ticks_us()-start>event_at) {
        /* Real menu key events, paired releases; no engine state is altered. */
        static const SDL_Scancode sequence[]={SDL_SCANCODE_RETURN,SDL_SCANCODE_DOWN,
          SDL_SCANCODE_RETURN,SDL_SCANCODE_RETURN,SDL_SCANCODE_RETURN,SDL_SCANCODE_RETURN};
        keyboard_event(event,sequence[test_step/2],(test_step%2)==0); ++test_step; return 1;
    }
    return __real_SDL_PollEvent(event);
}
static void exit_platform(void) {
#if defined(__PSP__) && defined(NATIVE_TYRIAN_2000)
    write_flight_perf();
#endif
    port_platform_shutdown();
#ifdef __PSP__
    sceKernelExitGame();
#endif
}
void native_tyrian_frame(void) {
    audio_pump();
    if(!ready) { start=port_platform_ticks_us(); ready=true; }
    ++frames;
#ifdef NATIVE_SELFTEST
    if(testing) native_scenario_frame();
#endif
    if(testing && (frames<=3 || frames%30==0)) {
      FILE *progress=fopen("TYRIAN_PROGRESS.JSON","wb");
      if(progress) { fprintf(progress,"{\"frames\":%u,\"events\":%u,\"campaign\":%u,\"simulation\":%u,\"frame_elapsed_us\":%llu",frames,test_step,gameplay_frames,simulation_steps,(unsigned long long)(port_platform_ticks_us()-start));
#ifdef NATIVE_SELFTEST
        if(native_scenario_active()) native_scenario_report(progress);
#endif
        fputs("}\n",progress); fclose(progress); }
    }
    if(gameplay) ++gameplay_frames;
    if(testing) { uint32_t a,b,c;
      if(port_platform_read_pixel(100,100,&a) && port_platform_read_pixel(240,136,&b) && port_platform_read_pixel(360,180,&c) && (a||b||c)) ++colorful_frames; }
    uint64_t duration=18000000;
    bool scenario=false;
#ifdef NATIVE_SELFTEST
    duration=native_scenario_duration_us(); scenario=native_scenario_active();
#endif
    if(testing && port_platform_ticks_us()-start>duration) {
        if(engine_audio) SDL_LockAudioDevice(engine_audio);
        unsigned callbacks=audio_callbacks, nonzero=audio_nonzero;
        if(engine_audio) SDL_UnlockAudioDevice(engine_audio);
        PortStats pcm; port_platform_get_stats(&pcm);
        bool ok=frames>120 && colorful_frames>30 && (scenario?test_step>12:test_step==12) && gameplay_frames>30 && simulation_steps>30 && callbacks>30 && nonzero>30;
#ifdef NATIVE_SELFTEST
        if(scenario) ok=ok && native_scenario_pass();
        ok=ok && native_tyrian_palette_verified_colors()>=256 && native_tyrian_palette_updates()>0;
#endif
        bool storage=native_tyrian_storage_probe(); ok=ok && storage;
#ifdef __PSP__
        ok=ok && pcm.audio_played>44100;
#endif
        native_tyrian_capture();
        FILE *prior=fopen("TYRIAN_RESULT.JSON","rb"); if(prior) { fclose(prior); exit(1); }
        FILE *f=fopen("TYRIAN_RESULT.JSON","wb"); if(!f) exit(1);
        const char *music="enabled";
        uint64_t opl_samples=0;
#if defined(NATIVE_NUKED_OPL) || defined(NATIVE_FMOPL)
        extern uint64_t native_opl_samples(void); opl_samples=native_opl_samples();
        ok=ok && opl_samples>22050;
#endif
#ifdef NATIVE_TYRIAN_MUSIC_OFF
        music="disabled-fallback";
#endif
        fprintf(f,"{\"status\":\"%s\",\"frames\":%u,\"colorful_frames\":%u,\"input_events\":%u,\"gameplay_frames\":%u,\"simulation_steps\":%u,\"audio_callbacks\":%u,\"audio_nonzero\":%u,\"native_pcm_frames\":%llu,\"music\":\"%s\",\"opl_samples\":%llu,\"save_roundtrip\":%s",ok?"PASS":"FAIL",frames,colorful_frames,test_step,gameplay_frames,simulation_steps,callbacks,nonzero,(unsigned long long)pcm.audio_played,music,(unsigned long long)opl_samples,storage?"true":"false");
#ifdef NATIVE_SELFTEST
        fprintf(f,",\"palette_updates\":%llu,\"palette_verified_colors\":%llu",
          (unsigned long long)native_tyrian_palette_updates(),(unsigned long long)native_tyrian_palette_verified_colors());
        fprintf(f,",\"forecast_vectors\":%u,\"forecast_signature\":%" PRIu32,
          NATIVE_PATH_VECTOR_COUNT,native_scenario_path_signature());
        if(scenario) native_scenario_report(f);
#endif
        fputs("}\n",f);
        fclose(f); exit(ok?0:1);
    }
}
int main(int argc,char **argv) {
    (void)argc; (void)argv;
#ifdef __PSP__
    char directory[768]; if(argc>0 && argv[0]) {
      snprintf(directory,sizeof(directory),"%s",argv[0]); char *slash=strrchr(directory,'/');
      if(slash) { *slash=0; if(chdir(directory)) return 1; } }
#endif
#ifdef NATIVE_SELFTEST
    testing=true;
    if(!native_scenario_init()) return 2;
#endif
    /* Controlled local config/save location; never use the user's home. */
    setenv("XDG_CONFIG_HOME",".",1);
    atexit(exit_platform); SDL_SetMainReady();
#ifdef NATIVE_TYRIAN_2000
#ifdef __PSP__
    scePowerSetClockFrequency(333, 333, 166);
#endif
    char *args[]={"opentyrian2000","--data=data","--no-joystick",NULL};
    return tyrian_main(3,args);
#else
    char *args[]={"dos2psp-tyrian","--data=data","--no-joystick","--no-xmas",NULL};
#ifdef NATIVE_TYRIAN_NO_AUDIO
    char *silent_args[]={"dos2psp-tyrian","--data=data","--no-joystick","--no-xmas","--no-sound",NULL};
    return tyrian_main(5,silent_args);
#else
    return tyrian_main(4,args);
#endif
#endif
}
