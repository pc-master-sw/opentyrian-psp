#ifndef NATIVE_TYRIAN_PROBE_PATH_H
#define NATIVE_TYRIAN_PROBE_PATH_H
#include "probe_bot.h"
/* Test-only forecast of standard single-player keyboard motion. See pinned
 * mainint.c JE_playerMovement and tyrian2.c enemy-shot loop (624e2f2).
 * Spawns, collisions/knockback and special movement effects are not predicted.
 * Only copies are advanced. The original engine remains authoritative. */
typedef struct { int x,y,vx,vy; unsigned fx,fy; } NativePathShip;
typedef struct { int x,y,vx,vy,ax,ay; unsigned tx,ty,ttl; } NativePathShot;
typedef struct {
    const NativeBotView *scene;
    NativePathShip ship;
    NativePathShot shots[60];
    bool body_collision[100];
    unsigned hit_x,hit_y;
} NativePathView;
typedef struct { int goal_x,score; unsigned collisions; } NativePathDecision;
void native_path_ship_step(NativePathShip *ship,int dx,int dy);
bool native_path_shot_step(NativePathShot *shot,int target_x,int target_y);
uint32_t native_probe_path(const NativePathView *view,bool aim,NativePathDecision *decision);
#endif
