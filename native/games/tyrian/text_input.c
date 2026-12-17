/* Native ASCII keyboard adapter. Original save/edit/serialization remains upstream. */
#include "text_input.h"
#include "port_keyboard.h"
#include "port_common.h"
#include "config.h"
#include "mainint.h"
#include "fonthand.h"
#include "palette.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef NATIVE_TYRIAN_2000
#define fontMap font_ascii
#endif
#ifdef NATIVE_SELFTEST
#include "scenario.h"
#endif
static bool requested, managed;
static char initial[PORT_KEYBOARD_MAX+1], replacement[PORT_KEYBOARD_MAX+1];
static unsigned erase_left, insert_at, queue_stage;
static bool accepted, queued, quit_requested, wait_score_fade;
static uint64_t event_at;
static uint32_t blocked_buttons;
uint32_t native_tyrian_text_buttons(uint32_t held) { return port_input_after_modal(held,&blocked_buttons); }
static NativeTextStats stats;
NativeTextStats native_tyrian_text_stats(void) { return stats; }
extern void __real_JE_operation(JE_byte), __real_SDL_StartTextInput(void), __real_SDL_StopTextInput(void);
extern void __real_fade_palette(Palette,int,unsigned int,unsigned int);
void __wrap_fade_palette(Palette colors,int steps,unsigned int first,unsigned int last) {
    __real_fade_palette(colors,steps,first,last);
    /* High-score entry fades after StartTextInput and discards all input
     * during that fade. Deliver the complete queued name only afterwards. */
    if(wait_score_fade) { wait_score_fade=false; event_at=port_platform_ticks_us(); }
}
void __wrap_JE_operation(JE_byte slot) {
    bool previous=requested, use=false;
#ifdef __PSP__
    use=true;
#endif
#ifdef NATIVE_SELFTEST
    use=native_scenario_keyboard_enabled();
    native_scenario_operation(true,performSave,slot);
#endif
    requested=use && performSave && slot>=1 && slot<=SAVE_FILES_NUM && slot%11!=0;
    if(requested) {
        memcpy(initial,saveFiles[slot-1].name,14); initial[14]=0;
        size_t length=strlen(initial); while(length && initial[length-1]==' ') initial[--length]=0;
    }
    __real_JE_operation(slot); requested=previous;
#ifdef NATIVE_SELFTEST
    native_scenario_operation(false,performSave,slot);
#endif
}
static bool panel_readback(void) {
    /* Vulkan buffered rendering in PPSSPP 1.20.4 can leave guest VRAM stale.
     * Keep the strict RGB check: T1 keyboard validation uses its software GE
     * renderer; hardware validation must still check the real PSP display. */
    uint32_t rgb; if(!port_platform_read_pixel(75,30,&rgb)) return false;
    stats.sampled=true; stats.sampled_rgb=rgb;
    const int expected[3]={0x26,0x3c,0x55};
    for(unsigned i=0;i<3;++i) { int c=(rgb>>(16-8*i))&255;
        int difference=c-expected[i]; if(difference<-8 || difference>8) return false; }
    return true;
}
void __wrap_SDL_StartTextInput(void) {
    /* The pinned engine has exactly two StartTextInput call sites: manual
     * save naming (JE_operation) and high-score entry (28 characters).
     * PC production keeps SDL text input; PSP uses the controller editor. */
    bool score=false;
#ifdef __PSP__
    score=!requested;
#endif
#ifdef NATIVE_SELFTEST
    score=!requested && native_scenario_score_enabled();
#endif
    managed=requested || score;
    if(!managed) { __real_SDL_StartTextInput(); return; }
    if(score) { initial[0]=0; ++stats.score_opened; }
    PortKeyboard editor; uint8_t *frame=malloc(320*200);
    accepted=false; quit_requested=false; replacement[0]=0;
    ++stats.opened;
    unsigned audio_before=native_tyrian_audio_callbacks();
    PortStats pcm_before, pcm_after; port_platform_get_stats(&pcm_before);
    if(frame && port_keyboard_init(&editor,initial,score?28:14)) {
        bool released=false; uint64_t deadline=UINT64_MAX;
#ifdef NATIVE_SELFTEST
        deadline=port_platform_ticks_us()+120000000;
#endif
        while(editor.result==PORT_KEYBOARD_EDITING) {
            native_tyrian_audio_tick(); PortInput input={0};
            if(!port_platform_poll_input(&input)) { editor.result=PORT_KEYBOARD_CANCELLED; break; }
            if(input.quit) quit_requested=true;
            if(!released) { if(!input.held) released=true; input.pressed=0; }
#ifdef NATIVE_SELFTEST
            else if(native_scenario_keyboard_enabled() && !input.quit && !input.suspended) native_scenario_keyboard_input(&editor,&input);
#endif
            port_keyboard_update(&editor,&input);
            blocked_buttons=input.held;
            if(editor.result==PORT_KEYBOARD_ACCEPTED) {
                for(unsigned i=0;i<editor.length;++i) if(editor.text[i]!=' ' && fontMap[(unsigned char)editor.text[i]]==-1) {
                    editor.result=PORT_KEYBOARD_EDITING; editor.invalid_ascii=true; break;
                }
            }
            if(port_platform_ticks_us()>=deadline) editor.result=PORT_KEYBOARD_CANCELLED;
            if(input.suspended) { port_platform_sleep_us(10000); continue; }
            if(!port_keyboard_draw_title(&editor,frame,320,score?"HIGH SCORE":"SAVE NAME") ||
               !port_platform_present_indexed(frame,320,200,320,port_keyboard_palette(),4)) {
                editor.result=PORT_KEYBOARD_CANCELLED; break;
            }
            ++stats.frames; if(panel_readback()) ++stats.readbacks;
#ifdef NATIVE_SELFTEST
            FILE *progress=fopen("TYRIAN_KEYBOARD_PROGRESS.JSON","wb");
            if(progress) { fprintf(progress,"{\"opened\":%u,\"frames\":%u,\"editing\":%s}\n",stats.opened,stats.frames,editor.result==PORT_KEYBOARD_EDITING?"true":"false"); fclose(progress); }
#endif
            port_platform_sleep_us(15000);
        }
        accepted=editor.result==PORT_KEYBOARD_ACCEPTED;
        if(accepted) memcpy(replacement,editor.text,sizeof(replacement));
    }
    free(frame); native_tyrian_audio_tick();
    stats.audio_callbacks+=native_tyrian_audio_callbacks()-audio_before;
    port_platform_get_stats(&pcm_after); stats.native_pcm_frames+=pcm_after.audio_played-pcm_before.audio_played;
    if(accepted) ++stats.accepted; else ++stats.cancelled;
    if(score) { if(accepted) ++stats.score_accepted; else ++stats.score_cancelled; }
    /* Pace one editing action at a time to avoid overflowing upstream's
     * 32-entry keyboard queue, including a maximum-length replacement. */
    erase_left=accepted?(unsigned)strlen(initial):0; insert_at=queue_stage=0;
    if(accepted && !strcmp(initial,replacement)) { erase_left=0; replacement[0]=0; }
    queued=true; wait_score_fade=score; event_at=port_platform_ticks_us();
}
void __wrap_SDL_StopTextInput(void) { if(!managed) __real_SDL_StopTextInput(); managed=false; }
static void key(SDL_Event *event,SDL_Scancode scan,SDL_Keycode symbol,bool down) {
    memset(event,0,sizeof(*event)); event->type=down?SDL_KEYDOWN:SDL_KEYUP;
    event->key.state=down?SDL_PRESSED:SDL_RELEASED;
    event->key.keysym.scancode=scan; event->key.keysym.sym=symbol;
}
int native_tyrian_text_event(SDL_Event *event) {
    if(!queued) return 0;
    if(wait_score_fade) return -1;
    uint64_t now=port_platform_ticks_us(); if(now<event_at) return -1;
    event_at=now+80000;
    if(quit_requested) { memset(event,0,sizeof(*event)); event->type=SDL_QUIT; queued=false; return 1; }
    if(erase_left) {
        key(event,SDL_SCANCODE_BACKSPACE,SDLK_BACKSPACE,queue_stage==0);
        if(++queue_stage==2) { queue_stage=0; --erase_left; } return 1;
    }
    if(replacement[insert_at]) {
        memset(event,0,sizeof(*event)); event->type=SDL_TEXTINPUT; event->text.text[0]=replacement[insert_at++]; return 1;
    }
    key(event,accepted?SDL_SCANCODE_RETURN:SDL_SCANCODE_ESCAPE,accepted?SDLK_RETURN:SDLK_ESCAPE,queue_stage==0);
    if(++queue_stage==2) { queue_stage=0; queued=false; } return 1;
}
