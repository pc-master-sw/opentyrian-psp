#ifndef NATIVE_TYRIAN_CONTROLS_H
#define NATIVE_TYRIAN_CONTROLS_H
#include "port_platform.h"
#include <SDL.h>
/* Drain transitions for the same held snapshot until false. Aliased buttons
 * keep their shared key held until the final physical button is released. */
bool native_tyrian_key_transition(uint32_t held,uint32_t *previous,SDL_Event *event);
#endif
