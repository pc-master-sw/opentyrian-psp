/* DOS2PSP adapter: OpenTyrian's three used OPL calls -> Nuked OPL3.
 * GPL-2.0-or-later; preserve the external Nuked LGPL-2.1-or-later notices.
 * Reset stays in OPL2 mode. The game writes direct 8-bit OPL registers.
 * This is a different chip implementation, not a bit-identical float rewrite
 * of the old DOSBox-derived synthesizer. No DOS/ISA timer API is invented. */
#include "opl.h"
#include "opl3.h"
#include <stdlib.h>
static opl3_chip chip;
static bool ready;
static uint64_t rendered_samples;
uint64_t native_opl_samples(void) { return rendered_samples; }
void adlib_init(Bit32u samplerate) {
    if(samplerate<8000 || samplerate>96000) abort();
    OPL3_Reset(&chip,samplerate); ready=true; rendered_samples=0;
}
void adlib_write(Bitu index,Bit8u value) {
    if(!ready || index>255) abort();
    OPL3_WriteReg(&chip,(uint16_t)index,value);
}
void adlib_getsample(Bit16s *samples,Bits count) {
    if(!ready || count<0 || (!samples && count)) abort();
    for(Bits i=0;i<count;++i) {
        int16_t stereo[2]; OPL3_GenerateResampled(&chip,stereo);
        samples[i]=(int16_t)(((int32_t)stereo[0]+stereo[1])/2);
    }
    rendered_samples+=(uint64_t)count;
}
