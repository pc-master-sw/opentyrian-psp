#include "controls.h"
#include "probe_input.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    uint32_t previous=0; SDL_Event event;
    assert(native_tyrian_key_transition(PORT_START,&previous,&event) && event.type==SDL_KEYDOWN && event.key.keysym.scancode==SDL_SCANCODE_RETURN);
    assert(event.key.keysym.sym==SDLK_RETURN);
    /* Mapper must work without SDL video on the GE backend. Compare its
     * fixed symbols with the initialized SDL host keymap afterwards. */
    assert(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_EVENTS)==0);
    assert(!native_tyrian_key_transition(PORT_START|PORT_ACTION3,&previous,&event));
    assert(!native_tyrian_key_transition(PORT_ACTION3,&previous,&event));
    assert(native_tyrian_key_transition(0,&previous,&event) && event.type==SDL_KEYUP && event.key.keysym.scancode==SDL_SCANCODE_RETURN);
    const SDL_Scancode scans[]={SDL_SCANCODE_UP,SDL_SCANCODE_DOWN,SDL_SCANCODE_LEFT,SDL_SCANCODE_RIGHT,
      SDL_SCANCODE_SPACE,SDL_SCANCODE_ESCAPE,SDL_SCANCODE_RETURN,SDL_SCANCODE_P,SDL_SCANCODE_LCTRL,SDL_SCANCODE_LALT};
    bool keys[SDL_NUM_SCANCODES]={0};
    for(uint32_t held=0;held<4096;++held) {
        unsigned events=0;
        while(native_tyrian_key_transition(held,&previous,&event)) {
            assert(++events<=10);
            SDL_Scancode scan=event.key.keysym.scancode;
            assert(event.key.keysym.sym==SDL_GetKeyFromScancode(scan));
            bool down=event.type==SDL_KEYDOWN;
            assert(keys[scan]!=down); keys[scan]=down;
        }
        const bool expected[]={held&PORT_UP,held&PORT_DOWN,held&PORT_LEFT,held&PORT_RIGHT,held&PORT_FIRE,held&PORT_ALT,
          held&(PORT_START|PORT_ACTION3),held&(PORT_SELECT|PORT_ACTION4),held&PORT_LEFT_TRIGGER,held&PORT_RIGHT_TRIGGER};
        for(unsigned i=0;i<10;++i) assert(keys[scans[i]]==expected[i]);
    }
    while(native_tyrian_key_transition(0,&previous,&event)) keys[event.key.keysym.scancode]=false;
    for(unsigned i=0;i<SDL_NUM_SCANCODES;++i) assert(!keys[i]);
    /* Drain gameplay keys before pressing the same direction in a menu. */
    uint32_t buttons=PORT_UP|PORT_DOWN|PORT_FIRE|PORT_START|PORT_ACTION3;
    previous=buttons; unsigned released=0;
    while(native_probe_release_gameplay(&buttons,&previous,&event)) {
        assert(event.type==SDL_KEYUP && ++released<=3);
        assert(event.key.keysym.scancode!=SDL_SCANCODE_RETURN);
    }
    assert(released==3 && buttons==(PORT_START|PORT_ACTION3));
    assert(native_tyrian_key_transition(PORT_DOWN|PORT_ACTION3,&previous,&event));
    assert(event.type==SDL_KEYDOWN && event.key.keysym.scancode==SDL_SCANCODE_DOWN);
    assert(!native_tyrian_key_transition(0,NULL,&event));
    assert(!native_tyrian_key_transition(0,&previous,NULL));
    puts("Tyrian controls PASS: all 4096 held states, alias handover, simultaneous keys, releases");
    SDL_Quit();
    return 0;
}
