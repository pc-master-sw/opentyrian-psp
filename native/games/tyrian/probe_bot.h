#ifndef NATIVE_TYRIAN_PROBE_BOT_H
#define NATIVE_TYRIAN_PROBE_BOT_H
#include "port_platform.h"
/* Test-only observations. Coordinates/velocities must fit the DOS engine's
 * signed 16-bit domain. The policy returns movement buttons, never game writes. */
typedef struct { int x,y,vx,vy; unsigned armor,link; } NativeBotEnemy;
typedef struct { int x,y,vx,vy; } NativeBotShot;
typedef struct {
    int x,y;
    bool scroll_stalled;
    unsigned sweep_step;
    unsigned enemy_count,shot_count,boss_link[2];
    NativeBotEnemy enemies[100]; NativeBotShot shots[60];
} NativeBotView;
uint32_t native_probe_bot(const NativeBotView *view,bool aim_boss);
uint32_t native_probe_bot_observed(const NativeBotView *view,bool aim_boss,int *goal_x);
#endif
