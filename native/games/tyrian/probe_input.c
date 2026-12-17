/* DOS2PSP GPL-2.0-or-later. Integration-driver handoff, excluded from production. */
#include "probe_input.h"
bool native_probe_release_gameplay(uint32_t *buttons,uint32_t *previous,SDL_Event *event) {
    uint32_t target=*buttons&~(PORT_UP|PORT_DOWN|PORT_LEFT|PORT_RIGHT|PORT_FIRE);
    if(!native_tyrian_key_transition(target,previous,event)) return false;
    *buttons=*previous; return true;
}
