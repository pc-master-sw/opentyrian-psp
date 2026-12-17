/* Platform adapter for OpenTyrian (GPL-2.0-or-later), written for DOS2PSP.
 * Engine remains the pinned external source; no game data is compiled in. */
#include "video.h"
#include "palette.h"
#include "port_common.h"
#include <stdlib.h>
#include <string.h>
#ifdef NATIVE_TYRIAN_2000
const char *const scaling_mode_names[ScalingMode_MAX]={"Fit 4:3","Full Screen"};
#else
const char *const scaling_mode_names[ScalingMode_MAX]={"Center","Integer","Fit 8:5","Fit 4:3"};
#endif
int fullscreen_display;
ScalingMode scaling_mode=SCALE_ASPECT_4_3;
SDL_Surface *VGAScreen,*VGAScreenSeg,*VGAScreen2,*game_screen;
SDL_Window *main_window;
SDL_PixelFormat *main_window_tex_format;
static PortPaletteCache palette_cache;
uint64_t native_tyrian_palette_updates(void) { return palette_cache.updates; }
#ifdef NATIVE_SELFTEST
static uint64_t palette_probe_frames, palette_verified_colors;
uint64_t native_tyrian_palette_verified_colors(void) { return palette_verified_colors; }
#endif
extern void native_tyrian_frame(void);
#if defined(__PSP__) && defined(NATIVE_TYRIAN_2000)
extern void native_tyrian_present_timing(uint64_t started);
#endif
void native_tyrian_capture(void) {
    FILE *f=fopen("TYRIAN_FRAME.PPM","wb"); if(!f) return;
    fprintf(f,"P6\n320 200\n255\n");
    Uint8 *image=malloc(320*200*3); if(!image) { fclose(f); return; }
    for(int y=0;y<200;++y) for(int x=0;x<320;++x) {
      Uint8 *bytes=image+(y*320+x)*3; Uint8 index=((Uint8*)VGAScreen->pixels)[y*VGAScreen->pitch+x];
      SDL_GetRGB(rgb_palette[index],main_window_tex_format,bytes,bytes+1,bytes+2);
    }
    fwrite(image,1,320*200*3,f); free(image); fclose(f);
}
void init_video(void) {
    memset(&palette_cache,0,sizeof(palette_cache));
#ifdef NATIVE_SELFTEST
    palette_probe_frames=palette_verified_colors=0;
#endif
    PortConfig cfg={"DOS2PSP Tyrian",320,200,true,".",
#ifdef __PSP__
      true
#else
      false
#endif
    };
    if(!port_platform_init(&cfg)) exit(1);
    VGAScreen=VGAScreenSeg=SDL_CreateRGBSurface(0,320,200,8,0,0,0,0);
    VGAScreen2=SDL_CreateRGBSurface(0,320,200,8,0,0,0,0);
    game_screen=SDL_CreateRGBSurface(0,320,200,8,0,0,0,0);
    main_window_tex_format=SDL_AllocFormat(SDL_PIXELFORMAT_RGB888);
    if(!VGAScreen || !VGAScreen2 || !game_screen || !main_window_tex_format) exit(1);
    /* entry.c registered final platform cleanup before the engine registered
     * SDL_Quit; SDL audio must stop before disabling the GU display. */
}
void deinit_video(void) {
    memset(&palette_cache,0,sizeof(palette_cache));
    SDL_FreeSurface(VGAScreenSeg); SDL_FreeSurface(VGAScreen2); SDL_FreeSurface(game_screen);
    VGAScreen=VGAScreenSeg=VGAScreen2=game_screen=NULL;
    SDL_FreeFormat(main_window_tex_format); main_window_tex_format=NULL;
}
void video_on_win_resize(void) { }
void reinit_fullscreen(int display) { fullscreen_display=display; }
void toggle_fullscreen(void) { }
/* GE replaces software scalers. Only the unfiltered scaler is supported. */
bool init_scaler(unsigned int index) { return index==0; }
#ifdef NATIVE_TYRIAN_2000
bool set_scaling_mode_by_name(const char *name)
{
    for (unsigned i = 0; i < ScalingMode_MAX; ++i) {
        if (strcmp(name, scaling_mode_names[i]) == 0) {
            scaling_mode = i;
            return true;
        }
    }
    return false;
}
#else
bool set_scaling_mode_by_name(const char *name) { return !strcmp(name,"Fit 4:3"); }
#endif
void JE_clr256(SDL_Surface *s) { SDL_FillRect(s,NULL,0); }
void JE_showVGA(void) {
#if defined(__PSP__) && defined(NATIVE_TYRIAN_2000)
    const uint64_t present_start = port_platform_ticks_us();
#endif
    /* init_video fixes the source format to SDL_PIXELFORMAT_RGB888.
     * Preserve every fade change; stable palettes reuse their conversion. */
#ifdef NATIVE_SELFTEST
    uint64_t previous_updates=palette_cache.updates;
#endif
    bool valid=port_palette_cache_rgb888(&palette_cache,rgb_palette,256);
#ifdef NATIVE_SELFTEST
    ++palette_probe_frames;
    /* Differential oracle on the actual host/MIPS palettes, including every
     * fade change and periodic stable frames. Absent from production builds. */
    if(valid && (previous_updates!=palette_cache.updates || palette_probe_frames%120==0)) {
        for(unsigned i=0;i<256;++i) {
            Uint8 r,g,b; SDL_GetRGB(rgb_palette[i],main_window_tex_format,&r,&g,&b);
            uint32_t expected=((uint32_t)r<<24)|((uint32_t)g<<16)|((uint32_t)b<<8)|255;
            ++palette_verified_colors;
            if(palette_cache.rgba[i]!=expected) valid=false;
        }
    }
#endif
#ifdef NATIVE_TYRIAN_2000
    port_platform_set_stretch(scaling_mode == SCALE_STRETCH);
#endif
    if(!valid || !port_platform_present_indexed(VGAScreen->pixels,320,200,VGAScreen->pitch,palette_cache.rgba,256)) {
      PortStats s; port_platform_get_stats(&s); FILE *f=fopen("TYRIAN_FAILURE.JSON","wb");
      if(f) { fprintf(f,"{\"presented\":%llu,\"width\":%d,\"height\":%d,\"pitch\":%d}\n",(unsigned long long)s.presented,VGAScreen->w,VGAScreen->h,VGAScreen->pitch); fclose(f); }
      exit(1);
    }
#if defined(__PSP__) && defined(NATIVE_TYRIAN_2000)
    native_tyrian_present_timing(present_start);
#endif
    native_tyrian_frame();
}
static PortViewport viewport(void)
{
#ifdef NATIVE_TYRIAN_2000
    if (scaling_mode == SCALE_STRETCH) return (PortViewport){0, 0, 480, 272};
#endif
    return port_viewport(480,272,320,200,true);
}
void mapScreenPointToWindow(Sint32 *x,Sint32 *y) {
    PortViewport v=viewport(); *x=(2**x+1)*v.width/640+v.x; *y=(2**y+1)*v.height/400+v.y;
}
void mapWindowPointToScreen(Sint32 *x,Sint32 *y) {
    PortViewport v=viewport(); *x=(2*(*x-v.x)+1)*320/(2*v.width); *y=(2*(*y-v.y)+1)*200/(2*v.height);
}
void scaleWindowDistanceToScreen(Sint32 *x,Sint32 *y) {
    PortViewport v=viewport(); *x=*x*320/v.width; *y=*y*200/v.height;
}
