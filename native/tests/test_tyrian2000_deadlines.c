#include <assert.h>
#include "nortsong.h"

static Uint32 ticks;
static Uint32 slept;

Uint32 SDLCALL SDL_GetTicks(void)
{
    return ticks;
}

void SDLCALL SDL_Delay(Uint32 ms)
{
    slept += ms;
}

static void check_deadlines(Uint32 now)
{
    ticks = now;
    slept = 0;
    setDelay(2);
    setDelay2(6);
    assert(getDelayTicks() == 28);
    assert(getDelayTicks2() == 86);
    wait_delay();
    assert(slept == 28);

    ticks += 29;
    assert(getDelayTicks() == 0);
    assert(getDelayTicks2() == 57);
    wait_delay();
    assert(slept == 28);
}

int main(void)
{
    check_deadlines(1000);
    for (Uint32 phase = 0; phase < 512; ++phase)
        check_deadlines(0xbd320800u + phase);
    check_deadlines(0xfffffff0u);
}
