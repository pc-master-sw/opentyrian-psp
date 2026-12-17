/* Own synthetic trajectories: GPL-2.0-or-later, no game snapshots/assets. */
#include "probe_path_vectors.h"
static uint32_t random_word(uint32_t *s) { return *s=*s*1664525u+1013904223u; }
static void word(uint32_t *h,uint32_t v) {
    for(unsigned i=0;i<4;++i) { *h=(*h^(v&255u))*16777619u; v>>=8; }
}
uint32_t native_path_signature_with(NativePathShipStep ship,NativePathShotStep shot) {
    if(!ship || !shot) return 0;
    uint32_t state=71,hash=2166136261u;
    for(unsigned i=0;i<NATIVE_PATH_VECTOR_COUNT/2;++i) {
        NativePathShip s={0};
        s.x=40+(int)(random_word(&state)%217); s.y=10+(int)(random_word(&state)%151);
        s.vx=(int)(random_word(&state)%9)-4; s.vy=(int)(random_word(&state)%9)-4;
        s.fx=random_word(&state)%2; s.fy=random_word(&state)%3;
        for(unsigned t=0;t<12;++t) {
            int dx=(int)(random_word(&state)%3)-1; int dy=(int)(random_word(&state)%3)-1;
            ship(&s,dx,dy);
            word(&hash,(uint32_t)s.x); word(&hash,(uint32_t)s.y); word(&hash,(uint32_t)s.vx); word(&hash,(uint32_t)s.vy);
            word(&hash,s.fx); word(&hash,s.fy);
        }
        NativePathShot b={0};
        b.x=1+(int)(random_word(&state)%275); b.y=(int)(random_word(&state)%204)-13;
        b.vx=(int)(random_word(&state)%17)-8; b.vy=(int)(random_word(&state)%17)-8;
        b.ax=(int)(random_word(&state)%5)-2; b.ay=(int)(random_word(&state)%5)-2;
        b.tx=random_word(&state)%5; b.ty=random_word(&state)%5; b.ttl=random_word(&state)%256;
        int target_x=40+(int)(random_word(&state)%217); int target_y=10+(int)(random_word(&state)%151);
        for(unsigned t=0;t<12;++t) {
            bool active=shot(&b,target_x,target_y); word(&hash,active?1:0); if(!active) break;
            word(&hash,(uint32_t)b.x); word(&hash,(uint32_t)b.y); word(&hash,(uint32_t)b.vx); word(&hash,(uint32_t)b.vy);
            word(&hash,b.ttl);
        }
    }
    return hash;
}
uint32_t native_path_signature(void) { return native_path_signature_with(native_path_ship_step,native_path_shot_step); }
