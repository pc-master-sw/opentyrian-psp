/* DOS2PSP GPL-2.0-or-later. Automated integration probes, not game logic. */
#include "scenario.h"
#include "controls.h"
#include "port_platform.h"
#include "config.h"
#include "episodes.h"
#include "mainint.h"
#include "player.h"
#include "varz.h"
#include "text_input.h"
#include "keyboard.h"
#include "shots.h"
#include "tyrian2.h"
#include "probe_bot.h"
#include "probe_input.h"
#include "probe_path.h"
#include "probe_path_vectors.h"
static uint32_t path_signature;
uint32_t native_scenario_path_signature(void) { return path_signature; }
#include <malloc.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>

enum Mode { SMOKE, SAVE, LOAD, SOAK };
enum Context { NONE, TITLE, GAME_SELECT, EPISODE, DIFFICULTY, SHOP, NAME, LOAD_SCREEN, PLAY, PAUSE, LEVEL_END, SCORE };
typedef struct { enum Context kind; unsigned index; uint64_t next; } Context;
static enum Mode mode;
static const char *mode_name="smoke";
static unsigned duration=18;
static Context context;
static SDL_Scancode release_scan;
static uint64_t release_at, last_memory_sample, last_step_at, began;
static unsigned events, steps, steps_at_load, steps_at_pause, pause_calls, pause_resumes;
static unsigned ui_saves, ui_loads, shop_entries, level_starts, unique_levels;
static unsigned observed_levels[32];
static uint32_t saved_projection, loaded_projection;
static bool load_matches, pause_requested, pause_stable;
static unsigned long long heap_peak, heap_last, heap_arena_peak;
static uint64_t maximum_step_gap;
static uint32_t scenario_buttons, previous_buttons;
static FILE *metrics;
static bool fire_down;
static SDL_Scancode direction_down;
static bool keyboard_mode, transition_mode, cancelled_unchanged;
static bool checkpoint_mode,aim_mode,upgrade_mode,predictive_mode;
static NativePathDecision path_decision;
static bool score_mode,score_cancel,score_fixture_done,score_name_matches,score_persisted;
static unsigned score_slot;
static uint32_t score_value;
static unsigned upgrades,upgrade_before_power,upgrade_after_power;
static uint32_t upgrade_before_cash,upgrade_after_cash;
static unsigned loaded_slot;
static unsigned last_location,last_location_level,stationary_steps;
static FILE *combat;
static Context operation_context;
static uint32_t operation_projection;
static unsigned operation_cancelled, completed_levels, stage_started_at;
static unsigned keyboard_letter, keyboard_action;
static uint64_t keyboard_at;
static const char *keyboard_word="NATIVE2";
static bool keyboard_prepared;
static unsigned keyboard_delete_left;
static uint32_t bot_wanted, bot_held;
static int bot_goal_x;
static uint32_t forecast_controls(const NativeBotView *view) {
    NativePathView path={.scene=view,
      .ship={player[0].x,player[0].y,player[0].x_velocity,player[0].y_velocity,player[0].x_friction_ticks,player[0].y_friction_ticks},
      .hit_x=player[0].shot_hit_area_x,.hit_y=player[0].shot_hit_area_y};
    unsigned i=0;
    for(unsigned b=0;b<ENEMY_SHOT_MAX;++b) if(!enemyShotAvail[b])
        path.shots[i++]=(NativePathShot){enemyShot[b].sx,enemyShot[b].sy,enemyShot[b].sxm,enemyShot[b].sym,
          enemyShot[b].sxc,enemyShot[b].syc,enemyShot[b].tx,enemyShot[b].ty,enemyShot[b].duration};
    i=0;
    for(unsigned e=0;e<100;++e) if(enemyAvail[e]==0 && !enemy[e].scoreitem)
        path.body_collision[i++]=(enemyDat[enemy[e].enemytype].explosiontype&1)==0;
    uint32_t result=native_probe_path(&path,aim_mode,&path_decision);
    bot_goal_x=path_decision.goal_x; return result;
}
static uint32_t dodge_controls(void) {
    NativeBotView view={.x=player[0].x,.y=player[0].y,.scroll_stalled=stopBackgrounds || stationary_steps>=120,.sweep_step=stationary_steps,.boss_link={boss_bar[0].link_num,boss_bar[1].link_num}};
    for(unsigned b=0;b<ENEMY_SHOT_MAX;++b) if(!enemyShotAvail[b])
        view.shots[view.shot_count++]=(NativeBotShot){enemyShot[b].sx,enemyShot[b].sy,enemyShot[b].sxm,enemyShot[b].sym};
    for(unsigned e=0;e<100;++e) if(enemyAvail[e]==0 && !enemy[e].scoreitem)
        view.enemies[view.enemy_count++]=(NativeBotEnemy){enemy[e].ex+enemy[e].mapoffset,enemy[e].ey,enemy[e].exc,enemy[e].eyc,enemy[e].armorleft,enemy[e].linknum};
    if(predictive_mode) return forecast_controls(&view);
    return native_probe_bot_observed(&view,aim_mode,&bot_goal_x);
}

bool native_scenario_init(void) {
    path_signature=native_path_signature(); if(path_signature!=NATIVE_PATH_SIGNATURE) return false;
    FILE *f=fopen("TYRIAN_TEST.CFG","rb");
    if(!f) return true;
    char name[16], extra; unsigned seconds;
    int n=fscanf(f,"%15s %u %c",name,&seconds,&extra); fclose(f);
    if(n!=2 || seconds<18 || seconds>900) return false;
    if(!strcmp(name,"save")) { mode=SAVE; mode_name="save"; }
    else if(!strcmp(name,"keyboard")) { mode=SAVE; mode_name="keyboard"; keyboard_mode=true; }
    else if(!strcmp(name,"keyboard-long")) { mode=SAVE; mode_name="keyboard-long"; keyboard_mode=true; keyboard_word="ABCDEFGHIJKLMN"; }
    else if(!strcmp(name,"keyboard-edit")) { mode=SAVE; mode_name="keyboard-edit"; keyboard_mode=true; keyboard_word="NATIVE EDIT 12"; }
    else if(!strcmp(name,"transition")) { mode=SAVE; mode_name="transition"; transition_mode=true; }
    else if(!strcmp(name,"checkpoint")) { mode=LOAD; mode_name="checkpoint"; transition_mode=checkpoint_mode=true; }
    else if(!strcmp(name,"campaign")) { mode=LOAD; mode_name="campaign"; transition_mode=checkpoint_mode=aim_mode=true; }
    else if(!strcmp(name,"campaign-buy")) { mode=LOAD; mode_name="campaign-buy"; transition_mode=checkpoint_mode=aim_mode=upgrade_mode=true; }
    else if(!strcmp(name,"campaign-path")) { mode=LOAD; mode_name="campaign-path"; transition_mode=checkpoint_mode=aim_mode=upgrade_mode=predictive_mode=true; }
    else if(!strcmp(name,"path-play")) { mode=LOAD; mode_name="path-play"; transition_mode=checkpoint_mode=aim_mode=predictive_mode=true; }
    else if(!strcmp(name,"shop")) { mode=LOAD; mode_name="shop"; transition_mode=checkpoint_mode=upgrade_mode=true; }
    else if(!strcmp(name,"score") || !strcmp(name,"score-cancel")) {
        mode=LOAD; score_mode=checkpoint_mode=true; score_cancel=!strcmp(name,"score-cancel");
        mode_name=score_cancel?"score-cancel":"score"; keyboard_word="ABCDEFGHIJKLMNOPQRSTUVWX1234";
    }
    else if(!strcmp(name,"load")) { mode=LOAD; mode_name="load"; }
    else if(!strcmp(name,"soak")) { mode=SOAK; mode_name="soak"; }
    else return false;
    FILE *prior=fopen("TYRIAN_METRICS.CSV","rb");
    if(prior) { fclose(prior); return false; }
    metrics=fopen("TYRIAN_METRICS.CSV","wb"); if(!metrics) return false;
    fputs("elapsed_us,context,simulation_steps,heap_used_bytes,heap_arena_bytes,native_pcm_frames\n",metrics);
    if(transition_mode) {
        combat=fopen("TYRIAN_COMBAT.CSV","wb"); if(!combat) return false;
        fputs("elapsed_us,level_id,location,steps,player_x,player_y,fire_key,fire_button,shots,boss0_link,boss0_armor,boss1_link,boss1_armor,enemy_i,enemy_x,enemy_y,enemy_armor,enemy_link,enemy_type,enemy_vx,enemy_vy\n",combat);
    }
    duration=seconds; began=port_platform_ticks_us(); return true;
}
bool native_scenario_active(void) { return mode!=SMOKE; }
uint64_t native_scenario_duration_us(void) { return (uint64_t)duration*1000000; }
static Context enter(enum Context kind) {
    Context previous=context;
    context=(Context){kind,0,port_platform_ticks_us()+(kind==TITLE?2500000:1200000)};
    return previous;
}
static void key(SDL_Event *event,SDL_Scancode scan,bool down) {
    uint32_t button=0;
    switch(scan) {
    case SDL_SCANCODE_UP:button=PORT_UP;break;
    case SDL_SCANCODE_DOWN:button=PORT_DOWN;break;
    case SDL_SCANCODE_LEFT:button=PORT_LEFT;break;
    case SDL_SCANCODE_RIGHT:button=PORT_RIGHT;break;
    case SDL_SCANCODE_SPACE:button=PORT_FIRE;break;
    case SDL_SCANCODE_ESCAPE:button=PORT_ALT;break;
    case SDL_SCANCODE_RETURN:button=PORT_ACTION3;break;
    case SDL_SCANCODE_P:button=PORT_ACTION4;break;
    default:fprintf(stderr,"Unsupported scenario control\n");exit(2);
    }
    if(down) scenario_buttons|=button; else scenario_buttons&=~button;
    if(!native_tyrian_key_transition(scenario_buttons,&previous_buttons,event)) {
        fprintf(stderr,"Duplicate scenario control transition\n"); exit(2);
    }
    ++events;
}
static void hash_word(uint32_t *hash,uint32_t word) {
    for(unsigned i=0;i<4;++i) { *hash=(*hash^(word&255))*16777619u; word>>=8; }
}
/* Canonical fixed-width save projection: independent of host long width,
 * struct padding and endianness. State is observed, not authored. */
static uint32_t projection(const JE_SaveFileType *s) {
    uint32_t hash=2166136261u;
    const uint32_t fields[]={s->level,s->score,s->score2,s->episode,s->difficulty,
      s->initialDifficulty,s->cubes,s->secretHint,s->input1,s->input2,s->gameHasRepeated};
    for(size_t i=0;i<sizeof(fields)/sizeof(*fields);++i) hash_word(&hash,fields[i]);
    for(size_t i=0;i<sizeof(s->items);++i) hash_word(&hash,s->items[i]);
    for(size_t i=0;i<sizeof(s->lastItems);++i) hash_word(&hash,s->lastItems[i]);
    for(size_t i=0;i<sizeof(s->power);++i) hash_word(&hash,s->power[i]);
    for(size_t i=0;i<sizeof(s->levelName);++i) hash_word(&hash,(unsigned char)s->levelName[i]);
    for(size_t i=0;i<sizeof(s->name);++i) hash_word(&hash,(unsigned char)s->name[i]);
    return hash;
}
static bool matches_items(const PlayerItems *p,const JE_byte *s,JE_byte initial) {
    const JE_byte actual[]={p->weapon[0].id,p->weapon[1].id,p->super_arcade_mode,
      p->sidekick[0],p->sidekick[1],p->generator,p->sidekick_level,p->sidekick_series,
      initial,p->shield,p->special,p->ship};
    return !memcmp(actual,s,sizeof(actual));
}

extern bool __real_titleScreen(void), __real_gameplaySelect(void), __real_episodeSelect(void), __real_difficultySelect(void), __real_JE_loadScreen(void);
#define BOOL_WRAP(function,kind) \
bool __wrap_##function(void) { Context old=enter(kind); bool result=__real_##function(); context=old; return result; }
BOOL_WRAP(titleScreen,TITLE)
BOOL_WRAP(gameplaySelect,GAME_SELECT)
BOOL_WRAP(episodeSelect,EPISODE)
BOOL_WRAP(difficultySelect,DIFFICULTY)
BOOL_WRAP(JE_loadScreen,LOAD_SCREEN)
extern void __real_JE_itemScreen(void), __real_JE_operation(JE_byte), __real_JE_saveGame(JE_byte,const char*), __real_JE_loadGame(JE_byte);
extern void __real_JE_pauseGame(void), __real_JE_endLevelAni(void);
void __wrap_JE_itemScreen(void) {
    Context old=enter(SHOP); ++shop_entries;
    unsigned power=player[0].items.weapon[0].power; uint32_t cash=player[0].cash;
    __real_JE_itemScreen();
    if(upgrade_mode && shop_entries==1) {
        upgrade_before_power=power; upgrade_after_power=player[0].items.weapon[0].power;
        upgrade_before_cash=cash; upgrade_after_cash=player[0].cash;
        if(upgrade_after_power>upgrade_before_power && upgrade_after_cash<upgrade_before_cash) ++upgrades;
    }
    context=old;
}
void native_scenario_operation(bool entering,bool saving,unsigned slot) {
    if(entering) {
        operation_context=context;
        operation_cancelled=native_tyrian_text_stats().cancelled;
        operation_projection=projection(&saveFiles[slot-1]);
        if(saving) enter(NAME);
    } else {
        if(keyboard_mode && native_tyrian_text_stats().cancelled>operation_cancelled)
            cancelled_unchanged=projection(&saveFiles[slot-1])==operation_projection;
        context=operation_context;
    }
}
void __wrap_JE_saveGame(JE_byte slot,const char *name) {
    bool manual=context.kind==NAME;
    __real_JE_saveGame(slot,name);
    if(manual && slot==1) { ++ui_saves; saved_projection=projection(&saveFiles[0]); }
    if(slot==11) {
        ++level_starts;
        stage_started_at=steps;
        unsigned id=((unsigned)episodeNum<<8)|saveLevel; bool found=false;
        for(unsigned i=0;i<unique_levels;++i) if(observed_levels[i]==id) found=true;
        if(!found && unique_levels<32) observed_levels[unique_levels++]=id;
    }
}
void __wrap_JE_loadGame(JE_byte slot) {
    bool ui=context.kind==LOAD_SCREEN;
    JE_SaveFileType expected=saveFiles[slot-1];
    __real_JE_loadGame(slot);
    if(ui) {
        ++ui_loads; loaded_slot=slot; steps_at_load=steps; loaded_projection=projection(&expected);
        load_matches=slot==(checkpoint_mode?11:1) && expected.level>0 && mainLevel==expected.level &&
          (uint32_t)player[0].cash==(uint32_t)expected.score && (uint32_t)player[1].cash==(uint32_t)expected.score2 &&
          episodeNum==expected.episode && difficultyLevel==expected.difficulty && initialDifficulty==expected.initialDifficulty &&
          cubeMax==expected.cubes && secretHint==expected.secretHint && inputDevice[0]==expected.input1 && inputDevice[1]==expected.input2 &&
          gameHasRepeated==expected.gameHasRepeated && !twoPlayerMode &&
          matches_items(&player[0].items,expected.items,initial_episode_num) &&
          matches_items(&player[0].last_items,expected.lastItems,0) &&
          player[0].items.weapon[0].power==expected.power[0] && player[0].items.weapon[1].power==expected.power[1];
        if(score_mode && load_matches && !score_fixture_done) {
            /* Isolated UI fixture, NOT an episode completion. Uses the score
             * earned in the copied checkpoint; no authored player state. */
            Context old=enter(SCORE); JE_highScoreCheck(); context=old;
            score_fixture_done=true;
            for(unsigned i=0;i<SAVE_FILES_NUM;++i) {
                fprintf(stderr,"Score UI observed slot %u value %d name [%.29s]\n",i+1,(int)saveFiles[i].highScore1,saveFiles[i].highScoreName);
                if(!strncmp(saveFiles[i].highScoreName,keyboard_word,28)) {
                    score_name_matches=true; score_slot=i+1; score_value=saveFiles[i].highScore1;
                }
            }
        }
    }
}
void __wrap_JE_pauseGame(void) {
    Context old=enter(PAUSE); uint64_t at=port_platform_ticks_us();
    ++pause_calls; steps_at_pause=steps;
    __real_JE_pauseGame();
    pause_stable=steps==steps_at_pause && port_platform_ticks_us()-at>=700000;
    ++pause_resumes; context=old;
}
void __wrap_JE_endLevelAni(void) {
    if(all_players_alive() && !playerEndLevel) ++completed_levels;
    Context old=enter(LEVEL_END); __real_JE_endLevelAni(); context=old;
}
bool native_scenario_keyboard_enabled(void) { return keyboard_mode || score_mode; }
bool native_scenario_score_enabled(void) { return score_mode; }
void native_scenario_keyboard_input(const PortKeyboard *editor,PortInput *input) {
    memset(input,0,sizeof(*input));
    uint64_t now=port_platform_ticks_us(); if(now<keyboard_at) return;
    keyboard_at=now+90000;
    NativeTextStats s=native_tyrian_text_stats();
    if((score_mode && score_cancel) || (!score_mode && s.opened==1)) { input->pressed=PORT_ALT; return; }
    if(!keyboard_prepared) { keyboard_delete_left=editor->length; keyboard_prepared=true; }
    if(keyboard_delete_left) { input->pressed=PORT_ACTION3; --keyboard_delete_left; ++keyboard_action; return; }
    const char *word=keyboard_word;
    if(!word[keyboard_letter]) { input->pressed=PORT_START; return; }
    const char *cell=strchr(port_keyboard_cells(),word[keyboard_letter]);
    unsigned target=(unsigned)(cell-port_keyboard_cells());
    if(editor->selected/6!=target/6) input->pressed=PORT_DOWN;
    else if(editor->selected%6!=target%6) input->pressed=PORT_RIGHT;
    else { input->pressed=PORT_FIRE; ++keyboard_letter; }
    ++keyboard_action;
}
void native_scenario_gameplay(bool entered) {
    if(!native_scenario_active()) return;
    context=(Context){entered?PLAY:NONE,0,port_platform_ticks_us()+1200000};
}
void native_scenario_simulation(void) {
    if(!native_scenario_active()) return;
    uint64_t now=port_platform_ticks_us();
    if(last_step_at && now-last_step_at>maximum_step_gap) maximum_step_gap=now-last_step_at;
    last_step_at=now; ++steps;
    if(last_location==(unsigned)curLoc && last_location_level==(unsigned)mainLevel) ++stationary_steps;
    else { stationary_steps=0; last_location=curLoc; last_location_level=mainLevel; }
    if(transition_mode && player[0].is_alive) bot_wanted=dodge_controls();
}
void native_scenario_frame(void) {
    if(!native_scenario_active()) return;
    uint64_t now=port_platform_ticks_us();
    if(now-last_memory_sample<1000000) return;
    last_memory_sample=now;
#ifdef __PSP__
    struct mallinfo memory=mallinfo();
#else
    struct mallinfo2 memory=mallinfo2();
#endif
    heap_last=(unsigned long long)memory.uordblks+memory.hblkhd;
    if(heap_last>heap_peak) heap_peak=heap_last;
    if(memory.arena>heap_arena_peak) heap_arena_peak=memory.arena;
    PortStats stats; port_platform_get_stats(&stats);
    fprintf(metrics,"%llu,%u,%u,%llu,%llu,%llu\n",(unsigned long long)(now-began),
      (unsigned)context.kind,steps,heap_last,(unsigned long long)memory.arena,(unsigned long long)stats.audio_played);
    fflush(metrics);
    if(combat && context.kind==PLAY) {
        unsigned shots=0; for(unsigned i=0;i<MAX_PWEAPON;++i) if(shotAvail[i]) ++shots;
        bool emitted=false;
        for(int e=-1;e<100;++e) {
            if(e>=0 && (enemyAvail[e]!=0 || enemy[e].scoreitem || enemy[e].armorleft==255)) continue;
            if(e<0 && emitted) continue;
            fprintf(combat,"%llu,%u,%u,%u,%d,%d,%u,%u,%u,%u,%u,%u,%u,%d,%d,%d,%u,%u,%u,%d,%d\n",
              (unsigned long long)(now-began),(unsigned)mainLevel,(unsigned)curLoc,steps,
              player[0].x,player[0].y,keysactive[keySettings[KEY_SETTING_FIRE]],button[0],shots,
              boss_bar[0].link_num,boss_bar[0].armor,boss_bar[1].link_num,boss_bar[1].armor,e,
              e<0?0:enemy[e].ex+enemy[e].mapoffset,e<0?0:enemy[e].ey,e<0?0:enemy[e].armorleft,
              e<0?0:enemy[e].linknum,e<0?0:enemy[e].enemytype,e<0?0:enemy[e].exc,e<0?0:enemy[e].eyc);
            emitted=true;
        }
        fflush(combat);
    }
}
int native_scenario_poll(SDL_Event *event) {
    if(!native_scenario_active()) return 0;
    uint64_t now=port_platform_ticks_us();
    if(release_scan && now>=release_at) { key(event,release_scan,false); release_scan=0; return 1; }
    if(release_scan) return 0;
    if(context.kind!=PLAY) {
        if(native_probe_release_gameplay(&scenario_buttons,&previous_buttons,event)) { ++events; return 1; }
        fire_down=false; direction_down=0; bot_held=bot_wanted=0;
    }
    if(now<context.next) return 0;
    SDL_Scancode scan=SDL_SCANCODE_UNKNOWN;
    unsigned index=context.index;
    switch(context.kind) {
    case TITLE:
        if(mode==SAVE) { if(index==0) scan=SDL_SCANCODE_RETURN; }
        else { if(index<2) scan=index==0?SDL_SCANCODE_DOWN:SDL_SCANCODE_RETURN; }
        break;
    case DIFFICULTY:
        if(transition_mode && index<2) scan=index==0?SDL_SCANCODE_UP:SDL_SCANCODE_RETURN;
        else if(!transition_mode && index==0) scan=SDL_SCANCODE_RETURN;
        break;
    case LOAD_SCREEN:
        if(checkpoint_mode) { if(index<10) scan=SDL_SCANCODE_DOWN; else if(index==10) scan=SDL_SCANCODE_RETURN; break; }
        if(index==0) scan=SDL_SCANCODE_RETURN;
        break;
    case GAME_SELECT: case EPISODE:
        if(index==0) scan=SDL_SCANCODE_RETURN;
        break;
    case SHOP:
        if(upgrade_mode && shop_entries==1) {
            /* Original Upgrade Ship -> Front Gun -> power arrows -> Done;
             * all costs and affordability remain in the engine. */
            static const SDL_Scancode sequence[]={SDL_SCANCODE_DOWN,SDL_SCANCODE_DOWN,SDL_SCANCODE_RETURN,
              SDL_SCANCODE_DOWN,SDL_SCANCODE_RETURN,SDL_SCANCODE_RIGHT,SDL_SCANCODE_RIGHT,SDL_SCANCODE_RIGHT,
              SDL_SCANCODE_RETURN,SDL_SCANCODE_RETURN,SDL_SCANCODE_ESCAPE,
              SDL_SCANCODE_DOWN,SDL_SCANCODE_DOWN,SDL_SCANCODE_RETURN,SDL_SCANCODE_RETURN};
            if(index<sizeof(sequence)/sizeof(*sequence)) scan=sequence[index];
            break;
        }
        if(mode==SAVE && ui_saves==0) {
            static const SDL_Scancode sequence[]={SDL_SCANCODE_DOWN,SDL_SCANCODE_DOWN,SDL_SCANCODE_DOWN,
              SDL_SCANCODE_RETURN,SDL_SCANCODE_DOWN,SDL_SCANCODE_RETURN,SDL_SCANCODE_RETURN};
            if(index<sizeof(sequence)/sizeof(*sequence)) scan=sequence[index];
            else if(keyboard_mode && index==7 && native_tyrian_text_stats().cancelled==1) scan=SDL_SCANCODE_RETURN;
        } else if(mode==SAVE && shop_entries==1) {
            /* Resume the original shop context after the nested naming menu. */
            static const SDL_Scancode sequence[]={SDL_SCANCODE_ESCAPE,SDL_SCANCODE_ESCAPE,
              SDL_SCANCODE_DOWN,SDL_SCANCODE_RETURN,SDL_SCANCODE_RETURN};
            unsigned base=keyboard_mode?8:7;
            if(index>=base && index-base<sizeof(sequence)/sizeof(*sequence)) scan=sequence[index-base];
        } else {
            static const SDL_Scancode sequence[]={SDL_SCANCODE_DOWN,SDL_SCANCODE_DOWN,SDL_SCANCODE_DOWN,
              SDL_SCANCODE_DOWN,SDL_SCANCODE_RETURN,SDL_SCANCODE_RETURN};
            if(index<sizeof(sequence)/sizeof(*sequence)) scan=sequence[index];
        }
        break;
    case NAME:
        if(keyboard_mode) break; // The real modal editor produces text/events.
        if(index<6) {
            memset(event,0,sizeof(*event)); event->type=SDL_TEXTINPUT;
            event->text.text[0]="NATIVE"[index]; ++events; ++context.index; context.next=now+400000; return 1;
        }
        if(index==6) scan=SDL_SCANCODE_RETURN;
        break;
    case PAUSE:
        if(index==0) scan=SDL_SCANCODE_RETURN;
        break;
    case SCORE: case LEVEL_END:
        scan=SDL_SCANCODE_RETURN;
        break;
    case PLAY:
        /* Death/scoring screens can wait for a fresh press while fire is
         * held. Acknowledge through normal input and let the engine retry. */
        if(last_step_at && now-last_step_at>5000000) { scan=SDL_SCANCODE_RETURN; break; }
        if(steps>steps_at_load+120 && !pause_requested) { pause_requested=true; scan=SDL_SCANCODE_P; break; }
        /* Real controls only, no cheats or invulnerability changes. */
        if(!fire_down) { fire_down=true; key(event,SDL_SCANCODE_SPACE,true); return 1; }
        if(transition_mode) {
            const uint32_t buttons[]={PORT_UP,PORT_DOWN,PORT_LEFT,PORT_RIGHT};
            const SDL_Scancode scans[]={SDL_SCANCODE_UP,SDL_SCANCODE_DOWN,SDL_SCANCODE_LEFT,SDL_SCANCODE_RIGHT};
            for(unsigned b=0;b<4;++b) if((bot_wanted^bot_held)&buttons[b]) {
                bool down=(bot_wanted&buttons[b])!=0;
                bot_held=(bot_held&~buttons[b])|(bot_wanted&buttons[b]); key(event,scans[b],down); return 1;
            }
            break;
        }
        {
            SDL_Scancode want=(steps/70)%2?SDL_SCANCODE_LEFT:SDL_SCANCODE_RIGHT;
            if(direction_down!=want) {
                if(direction_down) { key(event,direction_down,false); direction_down=0; return 1; }
                direction_down=want; key(event,want,true); return 1;
            }
        }
        break;
    default: break;
    }
    if(scan==SDL_SCANCODE_UNKNOWN) return 0;
    key(event,scan,true); release_scan=scan; release_at=now+80000;
    ++context.index; context.next=now+650000; return 1;
}
bool native_scenario_pass(void) {
    if(!native_scenario_active()) return true;
    if(score_mode) {
        NativeTextStats s=native_tyrian_text_stats();
        /* Verify the earned entry through the original disk deserializer,
         * restoring the observed in-memory table after this read-only probe. */
        JE_SaveFileType snapshot[SAVE_FILES_NUM]; memcpy(snapshot,saveFiles,sizeof(snapshot));
        loadSaves();
        if(score_slot && score_slot<=SAVE_FILES_NUM)
            score_persisted=!strncmp(saveFiles[score_slot-1].highScoreName,keyboard_word,28) &&
              (uint32_t)saveFiles[score_slot-1].highScore1==score_value;
        memcpy(saveFiles,snapshot,sizeof(snapshot));
        return ui_loads==1 && loaded_slot==11 && load_matches && score_fixture_done &&
          s.score_opened==1 && s.opened==1 && s.score_accepted==(score_cancel?0u:1u) &&
          s.score_cancelled==(score_cancel?1u:0u) && score_name_matches==!score_cancel &&
          (score_cancel || (score_persisted && score_value>0 && s.readbacks>=10 && s.audio_callbacks>=10)) &&
          s.readbacks>=1 && steps>=120 && level_starts>=1;
    }
    if(!level_starts || steps<120 || !pause_calls || pause_calls!=pause_resumes || !pause_stable || steps<steps_at_pause+120) return false;
    if(mode==SAVE) {
        if(keyboard_mode) {
            NativeTextStats s=native_tyrian_text_stats();
            if(s.opened!=2 || s.accepted!=1 || s.cancelled!=1 || !cancelled_unchanged ||
              s.frames<10 || s.readbacks<10 || s.audio_callbacks<10 || strncmp(saveFiles[0].name,keyboard_word,strlen(keyboard_word))) return false;
        }
        if(transition_mode && (completed_levels<1 || unique_levels<2 || steps-stage_started_at<120 ||
             !last_step_at || port_platform_ticks_us()-last_step_at>=10000000)) return false;
        return ui_saves==1 && saved_projection!=0;
    }
    if(mode==LOAD || mode==SOAK) return ui_loads==1 && load_matches && steps>steps_at_load+120 &&
      last_step_at && port_platform_ticks_us()-last_step_at<10000000 &&
      (!aim_mode || (completed_levels>=1 && unique_levels>=2 && steps-stage_started_at>=120)) &&
      (!upgrade_mode || upgrades==1);
    return false;
}
void native_scenario_report(FILE *out) {
    NativeTextStats keyboard=native_tyrian_text_stats();
    fprintf(out,",\"checkpoint_projection\":%" PRIu32 ",\"checkpoint_level\":%u,\"checkpoint_episode\":%u",
      saveFiles[10].level?projection(&saveFiles[10]):0,(unsigned)saveFiles[10].level,(unsigned)saveFiles[10].episode);
    fprintf(out,",\"bot_policy\":\"%s\",\"forecast_collisions\":%u,\"forecast_score\":%d",
      predictive_mode?"forecast12":"baseline",path_decision.collisions,path_decision.score);
    fprintf(out,",\"score_persisted\":%s",score_persisted?"true":"false");
    fprintf(out,",\"score_fixture\":%s,\"score_fixture_done\":%s,\"score_name_matches\":%s,\"score_slot\":%u,\"score_value\":%" PRIu32 ",\"score_opened\":%u,\"score_accepted\":%u,\"score_cancelled\":%u",
      score_mode?"true":"false",score_fixture_done?"true":"false",score_name_matches?"true":"false",score_slot,score_value,keyboard.score_opened,keyboard.score_accepted,keyboard.score_cancelled);
    fprintf(out,",\"scroll_stop\":%s,\"stagnant_steps\":%u,\"bot_goal_x\":%d,\"bot_buttons\":%u",stopBackgrounds?"true":"false",stationary_steps,bot_goal_x,(unsigned)bot_wanted);
    fprintf(out,",\"shop_upgrades\":%u,\"upgrade_before_power\":%u,\"upgrade_after_power\":%u,\"upgrade_before_cash\":%" PRIu32 ",\"upgrade_after_cash\":%" PRIu32,
      upgrades,upgrade_before_power,upgrade_after_power,upgrade_before_cash,upgrade_after_cash);
    fprintf(out,",\"loaded_slot\":%u,\"level_ids\":[",loaded_slot);
    for(unsigned i=0;i<unique_levels;++i) fprintf(out,"%s%u",i?",":"",observed_levels[i]);
    fputs("]",out);
    fprintf(out,",\"keyboard_opened\":%u,\"keyboard_accepted\":%u,\"keyboard_cancelled\":%u,\"keyboard_cancel_unchanged\":%s,\"keyboard_frames\":%u,\"keyboard_readbacks\":%u,\"keyboard_audio_callbacks\":%u,\"keyboard_pcm_frames\":%llu,\"keyboard_actions\":%u,\"keyboard_sample_rgb\":%" PRIu32 ",\"keyboard_sample_valid\":%s,\"completed_levels\":%u,\"stage_steps\":%u,\"level_id\":%u,\"level_location\":%u,\"player_alive\":%s,\"armor\":%u,\"shield\":%u",
      keyboard.opened,keyboard.accepted,keyboard.cancelled,cancelled_unchanged?"true":"false",keyboard.frames,keyboard.readbacks,keyboard.audio_callbacks,(unsigned long long)keyboard.native_pcm_frames,keyboard_action,
      keyboard.sampled_rgb,keyboard.sampled?"true":"false",completed_levels,steps-stage_started_at,(unsigned)mainLevel,(unsigned)curLoc,player[0].is_alive?"true":"false",player[0].armor,player[0].shield);
    fprintf(out,",\"scenario\":\"%s\",\"duration_seconds\":%u,\"scenario_events\":%u,\"ui_saves\":%u,\"ui_loads\":%u,\"load_matches\":%s,\"saved_projection\":%" PRIu32 ",\"loaded_projection\":%" PRIu32 ",\"steps_after_load\":%u,\"pause_calls\":%u,\"pause_resumes\":%u,\"pause_stable\":%s,\"steps_after_pause\":%u,\"level_starts\":%u,\"unique_levels\":%u,\"maximum_step_gap_us\":%llu,\"simulation_tail_gap_us\":%llu,\"heap_peak_bytes\":%llu,\"heap_final_bytes\":%llu,\"heap_arena_peak_bytes\":%llu,\"elapsed_us\":%llu",
      mode_name,duration,events,ui_saves,ui_loads,load_matches?"true":"false",saved_projection,loaded_projection,
      steps-steps_at_load,pause_calls,pause_resumes,pause_stable?"true":"false",steps-steps_at_pause,
      level_starts,unique_levels,(unsigned long long)maximum_step_gap,(unsigned long long)(port_platform_ticks_us()-last_step_at),heap_peak,heap_last,heap_arena_peak,
      (unsigned long long)(port_platform_ticks_us()-began));
}
