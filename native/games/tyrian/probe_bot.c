/* DOS2PSP GPL-2.0-or-later. Input policy for integration probes only. */
#include "probe_bot.h"
#include <stdlib.h>
#include <limits.h>
static int clamp(int value,int low,int high) { return value<low?low:value>high?high:value; }
uint32_t native_probe_bot_observed(const NativeBotView *v,bool aim_boss,int *goal_x) {
    if(goal_x) *goal_x=130;
    if(!v || v->enemy_count>100 || v->shot_count>60) return 0;
    /* A collision may push the ship outside the policy's preferred rectangle.
     * Recover with ordinary controls even if no 15-pixel candidate fits yet. */
    uint32_t recover=(v->x<24?PORT_RIGHT:v->x>235?PORT_LEFT:0)|(v->y<95?PORT_DOWN:v->y>180?PORT_UP:0);
    if(recover) return recover;
    int goal=130, target_distance=INT_MAX;
    /* Scan weak points when the level stops scrolling. A strong attraction to
     * one moving body can pull the ship into aimed shots. Keep the original
     * threat weights, and let this soft goal move across the full playfield. */
    if(aim_boss && v->scroll_stalled) {
        unsigned phase=v->sweep_step%400;
        goal=phase<200?28+(int)phase:228-(int)(phase-200);
    }
    if(aim_boss) for(unsigned i=0;i<v->enemy_count;++i) {
        const NativeBotEnemy *e=&v->enemies[i];
        if(!e->armor || e->armor>=255 || e->y<0 || e->y>v->y-25 || e->x<16 || e->x>250) continue;
        bool linked=e->link && (e->link==v->boss_link[0] || e->link==v->boss_link[1]);
        bool stationary=v->scroll_stalled && !e->vy;
        if(!linked && !stationary) continue;
        /* Do not chase vertically moving decoys into their collision path.
         * A horizontally moving platform can still carry a weak point. */
        int distance=abs(e->x-v->x)+(stationary?(int)e->armor*4:0);
        if(distance<target_distance) { target_distance=distance; goal=clamp(e->x,24,235); }
    }
    if(goal_x) *goal_x=goal;
    int best=INT_MAX; uint32_t chosen=0;
    for(int dy=-1;dy<=1;++dy) for(int dx=-1;dx<=1;++dx) {
        int px=v->x+dx*15,py=v->y+dy*15;
        if(px<24 || px>235 || py<95 || py>180) continue;
        int cost=abs(px-goal)+2*abs(py-163)+(dx||dy?4:0);
        for(unsigned b=0;b<v->shot_count;++b) for(int t=0;t<=12;t+=4) {
            int x=px-(v->shots[b].x+v->shots[b].vx*t),y=py-(v->shots[b].y+v->shots[b].vy*t);
            if(abs(x)>70 || abs(y)>70) continue;
            cost+=120000/(16+x*x+y*y);
        }
        for(unsigned e=0;e<v->enemy_count;++e) {
            int x=px-(v->enemies[e].x+v->enemies[e].vx*4),y=py-(v->enemies[e].y+v->enemies[e].vy*4);
            if(abs(x)<=70 && abs(y)<=70) cost+=100000/(16+x*x+y*y);
        }
        if(cost<best) { best=cost; chosen=(dx<0?PORT_LEFT:dx>0?PORT_RIGHT:0)|(dy<0?PORT_UP:dy>0?PORT_DOWN:0); }
    }
    return chosen;
}
uint32_t native_probe_bot(const NativeBotView *v,bool aim_boss) {
    return native_probe_bot_observed(v,aim_boss,NULL);
}
