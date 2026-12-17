/* Reuse the licensed, existing DOSBox PSP YM3812 chip with a narrow game API.
 * GPL-2.0-or-later; original ScummVM/Satoh notices remain in the snapshot. */
#include "opl.h"
#include <stdlib.h>
typedef unsigned int uint;
#include "fmopl.c"
static FM_OPL *native_chip;
static uint64_t rendered_samples;
uint64_t native_opl_samples(void) { return rendered_samples; }
void adlib_init(Bit32u samplerate) {
    if(samplerate<8000 || samplerate>96000) abort();
    if(native_chip) OPLDestroy(native_chip);
    cur_chip=NULL; // Invalidate the per-chip cache even if malloc reuses its address.
    native_chip=OPLCreate(OPL_TYPE_YM3812,3600000,(int)samplerate);
    if(!native_chip) abort();
    rendered_samples=0;
}
void adlib_write(Bitu index,Bit8u value) {
    if(!native_chip || index>255) abort();
    OPLWriteReg(native_chip,(int)index,value);
}
void adlib_getsample(Bit16s *samples,Bits count) {
    if(!native_chip || count<0 || count>65536 || (!samples && count)) abort();
    if(count) YM3812UpdateOne(native_chip,samples,(int)count);
    rendered_samples+=(uint64_t)count;
}
