#include "controls.h"
#include <string.h>
bool native_tyrian_key_transition(uint32_t held,uint32_t *previous,SDL_Event *event) {
    if(!previous || !event) return false;
    /* GE owns PSP video; SDL's video subsystem/keymap need not be initialized.
     * These virtual keyboard events have fixed SDL symbols, not a host layout. */
    static const struct { uint32_t mask; SDL_Scancode scan; SDL_Keycode sym; } keys[]={
      {PORT_UP,SDL_SCANCODE_UP,SDLK_UP},{PORT_DOWN,SDL_SCANCODE_DOWN,SDLK_DOWN},
      {PORT_LEFT,SDL_SCANCODE_LEFT,SDLK_LEFT},{PORT_RIGHT,SDL_SCANCODE_RIGHT,SDLK_RIGHT},
      {PORT_FIRE,SDL_SCANCODE_SPACE,SDLK_SPACE},{PORT_ALT,SDL_SCANCODE_ESCAPE,SDLK_ESCAPE},
      {PORT_START|PORT_ACTION3,SDL_SCANCODE_RETURN,SDLK_RETURN},{PORT_SELECT|PORT_ACTION4,SDL_SCANCODE_P,SDLK_p},
      {PORT_LEFT_TRIGGER,SDL_SCANCODE_LCTRL,SDLK_LCTRL},{PORT_RIGHT_TRIGGER,SDL_SCANCODE_LALT,SDLK_LALT}};
    for(size_t i=0;i<sizeof(keys)/sizeof(*keys);++i) {
        bool before=(*previous&keys[i].mask)!=0, after=(held&keys[i].mask)!=0;
        *previous=(*previous&~keys[i].mask)|(held&keys[i].mask);
        if(before!=after) {
            memset(event,0,sizeof(*event)); event->type=after?SDL_KEYDOWN:SDL_KEYUP;
            event->key.state=after?SDL_PRESSED:SDL_RELEASED;
            event->key.keysym.scancode=keys[i].scan;
            event->key.keysym.sym=keys[i].sym; return true;
        }
    }
    return false;
}
