#ifndef NATIVE_TYRIAN_PROBE_INPUT_H
#define NATIVE_TYRIAN_PROBE_INPUT_H
#include "controls.h"
/* Drain one held gameplay key on entering a menu; preserve UI buttons. */
bool native_probe_release_gameplay(uint32_t *buttons,uint32_t *previous,SDL_Event *event);
#endif
