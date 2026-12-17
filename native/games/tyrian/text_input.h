#ifndef NATIVE_TYRIAN_TEXT_INPUT_H
#define NATIVE_TYRIAN_TEXT_INPUT_H
#include <SDL.h>
#include <stdint.h>
#include <stdbool.h>
typedef struct { unsigned opened, accepted, cancelled, frames, readbacks, audio_callbacks;
                unsigned score_opened, score_accepted, score_cancelled;
                uint32_t sampled_rgb; bool sampled;
                uint64_t native_pcm_frames; } NativeTextStats;
/* 1: event, -1: exclusive queue waiting, 0: regular engine input. */
int native_tyrian_text_event(SDL_Event *event);
uint32_t native_tyrian_text_buttons(uint32_t held);
NativeTextStats native_tyrian_text_stats(void);
void native_tyrian_audio_tick(void);
unsigned native_tyrian_audio_callbacks(void);
#endif
