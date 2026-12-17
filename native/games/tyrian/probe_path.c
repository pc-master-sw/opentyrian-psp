/* DOS2PSP GPL-2.0-or-later. Forecast policy for integration tests only. */
#include "probe_path.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>
static int clamp(int v,int lo,int hi) { return v<lo?lo:v>hi?hi:v; }
static int friction(int v) { return v<0?v+1:v>0?v-1:0; }
void native_path_ship_step(NativePathShip *s,int dx,int dy) {
    dx=clamp(dx,-1,1); dy=clamp(dy,-1,1);
    s->x+=dx; s->y+=dy;
    if(s->fx) --s->fx; else { s->fx=1; s->vx=friction(s->vx); }
    if(s->fy) --s->fy; else { s->fy=2; s->vy=friction(s->vy); }
    s->vx=clamp(s->vx+dx,-4,4); s->vy=clamp(s->vy+dy,-4,4);
    s->x=clamp(s->x+s->vx,40,256); s->y=clamp(s->y+s->vy,10,160);
}
bool native_path_shot_step(NativePathShot *s,int x,int y) {
    if(!s->ttl) return false;
    s->vx+=s->ax; s->x+=s->vx;
    if(s->tx) { if(s->x>x) { if(s->vx>-(int)s->tx) --s->vx; }
                else if(s->vx<(int)s->tx) ++s->vx; }
    s->vy+=s->ay; s->y+=s->vy;
    if(s->ty) { if(s->y>y) { if(s->vy>-(int)s->ty) --s->vy; }
                else if(s->vy<(int)s->ty) ++s->vy; }
    --s->ttl;
    return s->x>0 && s->x<=275 && s->y>-14 && s->y<=190;
}
static bool hit(int x,int y,int px,int py,unsigned hx,unsigned hy) {
    return abs(x-px)<(int)hx && abs(y-py)<(int)hy;
}
uint32_t native_probe_path(const NativePathView *v,bool aim,NativePathDecision *out) {
    if(out) memset(out,0,sizeof(*out));
    if(!v || !v->scene) return 0;
    const NativeBotView *scene=v->scene;
    int goal=130; uint32_t fallback=native_probe_bot_observed(scene,aim,&goal);
    if(out) out->goal_x=goal;
    if(scene->enemy_count>100 || scene->shot_count>60 || v->hit_x<1 || v->hit_x>32 || v->hit_y<1 || v->hit_y>32 ||
       v->ship.fx>1 || v->ship.fy>2 || v->ship.vx < -4 || v->ship.vx > 4 || v->ship.vy < -4 || v->ship.vy > 4) return fallback;
    goal=clamp(goal,40,245);
    enum { HORIZON=12, ACTION_TICKS=3 };
    int best=INT_MAX; uint32_t chosen=0;
    for(int dy=-1;dy<=1;++dy) for(int dx=-1;dx<=1;++dx) {
        NativePathShip ship=v->ship;
        NativePathShot shots[60]; bool active[60];
        memcpy(shots,v->shots,scene->shot_count*sizeof(*shots));
        /* Observation occurs after player movement, before this tick's shot
         * update. That update cannot be avoided by next-tick controls. */
        for(unsigned b=0;b<scene->shot_count;++b) {
            active[b]=native_path_shot_step(&shots[b],ship.x,ship.y);
            if(active[b] && hit(shots[b].x,shots[b].y,ship.x,ship.y,v->hit_x,v->hit_y)) active[b]=false;
        }
        int cost=(dx||dy)?3:0; unsigned collisions=0;
        for(int t=1;t<=HORIZON;++t) {
            native_path_ship_step(&ship,t<=ACTION_TICKS?dx:0,t<=ACTION_TICKS?dy:0);
            for(unsigned b=0;b<scene->shot_count;++b) if(active[b]) {
                active[b]=native_path_shot_step(&shots[b],ship.x,ship.y);
                if(!active[b]) continue;
                int gx=abs(shots[b].x-ship.x)-(int)v->hit_x;
                int gy=abs(shots[b].y-ship.y)-(int)v->hit_y;
                if(gx<0 && gy<0) {
                    cost+=40000+(HORIZON-t)*2000; ++collisions; active[b]=false;
                } else {
                    gx=gx<0?0:gx; gy=gy<0?0:gy;
                    if(gx<6 && gy<6) cost+=120/(1+gx*gx+gy*gy);
                }
            }
            for(unsigned e=0;e<scene->enemy_count;++e) if(v->body_collision[e]) {
                const NativeBotEnemy *body=&scene->enemies[e];
                int x=body->x+body->vx*t, y=body->y+body->vy*t;
                if(hit(x,y,ship.x,ship.y,12,14)) { cost+=50000+(HORIZON-t)*2000; ++collisions; }
            }
            if(ship.y<80) cost+=(80-ship.y)*4;
        }
        cost+=4*abs(ship.x-goal)+2*abs(ship.y-150);
        if(cost<best) {
            best=cost; chosen=(dx<0?PORT_LEFT:dx>0?PORT_RIGHT:0)|(dy<0?PORT_UP:dy>0?PORT_DOWN:0);
            if(out) { out->goal_x=goal; out->score=cost; out->collisions=collisions; }
        }
    }
    return chosen;
}
