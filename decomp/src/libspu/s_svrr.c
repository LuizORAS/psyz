#include "libspu_private.h"

// The release turns linear: the mode bit is cleared with the rate.
void SpuSetVoiceRR(int vNum, u_short RR) {
    u16 x = SPUR_RAW(vNum * 8 + 5);

    x &= 0xFFC0;
    x |= RR;
    SPUW_RAW(vNum * 8 + 5, x);
    _spu_Fw1ts();
}
