/* Test-only serialization probe. Caller must use an isolated fresh test root. */
#include "config.h"
#include "file.h"
#include <string.h>
#include <stdio.h>
static bool probe_active;
extern File __real_userFileOpen(const char *filename,const char *mode);
File __wrap_userFileOpen(const char *filename,const char *mode) {
    if(probe_active && !strcmp(filename,"tyrian.sav")) filename="native-storage-probe.sav";
    return __real_userFileOpen(filename,mode);
}
bool native_tyrian_storage_probe(void) {
    probe_active=true;
    File existing=userFileOpen("tyrian.sav","rb");
    bool absent=existing.error; fileClose(&existing);
    if(!absent) { probe_active=false; return false; } // Preserve any existing probe.
    JE_SaveFileType original=saveFiles[0], expected;
    memset(&expected,0,sizeof(expected));
    expected.encode=0x1234; expected.level=7; expected.score=123456789; expected.score2=234567890;
    strcpy(expected.levelName,"V2 TEST"); strcpy(expected.name,"NATIVE TEST");
    strcpy(expected.highScoreName,"DOS2PSP STORAGE"); expected.highScore1=3456789;
    expected.highScore2=4567890; expected.highScoreDiff=2; expected.episode=1;
    expected.difficulty=2; expected.initialDifficulty=2; expected.input1=1; expected.input2=2;
    expected.power[0]=3; expected.power[1]=4; expected.cubes=2; expected.gameHasRepeated=true;
    for(size_t i=0;i<sizeof(expected.items);++i) expected.items[i]=(uint8_t)(i+1);
    for(size_t i=0;i<sizeof(expected.lastItems);++i) expected.lastItems[i]=(uint8_t)(i+2);
    saveFiles[0]=expected; saveSaves(); memset(&saveFiles[0],0,sizeof(saveFiles[0])); loadSaves();
    JE_SaveFileType *s=&saveFiles[0];
    bool ok=s->encode==expected.encode && s->level==expected.level && s->score==expected.score && s->score2==expected.score2 &&
      !strcmp(s->levelName,expected.levelName) && !strcmp(s->name,expected.name) &&
      !strcmp(s->highScoreName,expected.highScoreName) && s->highScore1==expected.highScore1 &&
      s->highScore2==expected.highScore2 && s->highScoreDiff==expected.highScoreDiff &&
      s->episode==expected.episode && s->difficulty==expected.difficulty && s->initialDifficulty==expected.initialDifficulty &&
      s->input1==expected.input1 && s->input2==expected.input2 && s->gameHasRepeated==expected.gameHasRepeated &&
      !memcmp(s->items,expected.items,sizeof(expected.items)) && !memcmp(s->lastItems,expected.lastItems,sizeof(expected.lastItems)) &&
      !memcmp(s->power,expected.power,sizeof(expected.power)) && s->cubes==expected.cubes;
    if(!ok) fprintf(stderr,"storage mismatch encode=%u/%u level=%u/%u score=%d/%d name=[%s]/[%s] high=[%s]/[%s] items=%d last=%d power=%d\n",
      s->encode,expected.encode,s->level,expected.level,(int)s->score,(int)expected.score,s->name,expected.name,
      s->highScoreName,expected.highScoreName,memcmp(s->items,expected.items,sizeof(expected.items)),
      memcmp(s->lastItems,expected.lastItems,sizeof(expected.lastItems)),memcmp(s->power,expected.power,sizeof(expected.power)));
    saveFiles[0]=original; probe_active=false; return ok;
}
